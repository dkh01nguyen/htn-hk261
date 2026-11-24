#include "services/web_portal.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>

#include "cJSON.h"
#include "esp_log.h"
#include "esp_system.h"
#include "mbedtls/base64.h"

#ifndef FW_VERSION
#define FW_VERSION "0.2.0"
#endif

namespace miot::services {

namespace {

constexpr const char* kTag = "web_portal";
constexpr uint16_t kHttpPort = 80U;
constexpr size_t kHttpStackBytes = 8192U;
constexpr uint16_t kMaxUriHandlers = 12U;
constexpr size_t kMaxRequestBodyBytes = 2048U;
constexpr size_t kMaxAuthHeaderBytes = 256U;
constexpr int kMaxRecvTimeouts = 3;
constexpr uint32_t kMutexTimeoutMs = 1000U;
constexpr uint64_t kRebootDelayUs = 500000ULL;
constexpr uint64_t kUsPerSecond = 1000000ULL;

constexpr uint8_t kDefaultScanMinId = 1U;
constexpr uint8_t kDefaultScanMaxId = 16U;

constexpr const char* kBasicPrefix = "Basic ";
constexpr size_t kBasicPrefixLen = 6U;

constexpr const char* kStatus200 = "200 OK";
constexpr const char* kStatus400 = "400 Bad Request";
constexpr const char* kStatus401 = "401 Unauthorized";
constexpr const char* kStatus413 = "413 Content Too Large";
constexpr const char* kStatus500 = "500 Internal Server Error";
constexpr const char* kStatus502 = "502 Bad Gateway";
constexpr const char* kStatus503 = "503 Service Unavailable";

class ScopedMutex {
public:
    explicit ScopedMutex(SemaphoreHandle_t mutex) : mutex_(mutex) {
        if (mutex_ != nullptr) {
            acquired_ = (xSemaphoreTake(mutex_, pdMS_TO_TICKS(kMutexTimeoutMs)) == pdTRUE);
        }
    }

    ~ScopedMutex() {
        if (acquired_ && mutex_ != nullptr) {
            xSemaphoreGive(mutex_);
        }
    }

    ScopedMutex(const ScopedMutex&) = delete;
    ScopedMutex& operator=(const ScopedMutex&) = delete;

    bool isAcquired() const { return acquired_; }

private:
    SemaphoreHandle_t mutex_;
    bool acquired_{false};
};

bool constantTimeEquals(const char* a, size_t aLen, const char* b, size_t bLen) {
    const size_t maxLen = std::max(aLen, bLen);
    uint8_t diff = (aLen == bLen) ? 0U : 1U;
    for (size_t i = 0; i < maxLen; ++i) {
        const uint8_t ca = (i < aLen) ? static_cast<uint8_t>(a[i]) : 0U;
        const uint8_t cb = (i < bLen) ? static_cast<uint8_t>(b[i]) : 0U;
        diff |= static_cast<uint8_t>(ca ^ cb);
    }
    return diff == 0U;
}

esp_err_t sendJsonResponse(httpd_req_t* req, const char* status, const char* jsonText) {
    httpd_resp_set_status(req, status);
    httpd_resp_set_type(req, "application/json");
    httpd_resp_set_hdr(req, "Cache-Control", "no-store");
    return httpd_resp_send(req, jsonText, HTTPD_RESP_USE_STRLEN);
}

esp_err_t sendJsonObject(httpd_req_t* req, const char* status, cJSON* root) {
    if (root == nullptr) {
        return sendJsonResponse(req, kStatus500, "{\"ok\":false,\"error\":\"Out of memory\"}");
    }
    char* serialized = cJSON_PrintUnformatted(root);
    cJSON_Delete(root);
    if (serialized == nullptr) {
        return sendJsonResponse(req, kStatus500, "{\"ok\":false,\"error\":\"Serialization error\"}");
    }
    const esp_err_t res = sendJsonResponse(req, status, serialized);
    cJSON_free(serialized);
    return res;
}

esp_err_t sendErrorJson(httpd_req_t* req, const char* status, const char* message) {
    cJSON* root = cJSON_CreateObject();
    if (root == nullptr) {
        return sendJsonResponse(req, status, "{\"ok\":false,\"error\":\"Error\"}");
    }
    cJSON_AddBoolToObject(root, "ok", false);
    cJSON_AddStringToObject(root, "error", message != nullptr ? message : "Unknown error");
    return sendJsonObject(req, status, root);
}

bool readRequestBody(httpd_req_t* req, std::string& outBody, const char*& outStatus, const char*& outErr) {
    if (req->content_len == 0U) {
        outStatus = kStatus400;
        outErr = "Empty request body";
        return false;
    }
    if (req->content_len > kMaxRequestBodyBytes) {
        outStatus = kStatus413;
        outErr = "Request body exceeds maximum size";
        return false;
    }

    outBody.resize(req->content_len);
    size_t received = 0U;
    int timeoutCount = 0;

    while (received < req->content_len) {
        const int n = httpd_req_recv(req, &outBody[received], req->content_len - received);
        if (n > 0) {
            received += static_cast<size_t>(n);
            continue;
        }
        if (n == HTTPD_SOCK_ERR_TIMEOUT && timeoutCount < kMaxRecvTimeouts) {
            ++timeoutCount;
            continue;
        }
        outStatus = kStatus400;
        outErr = "Failed to read request body";
        return false;
    }

    return true;
}

bool applyStringField(const cJSON* root,
                      const char* key,
                      char* dst,
                      size_t dstSize,
                      std::string& errOut) {
    const cJSON* item = cJSON_GetObjectItemCaseSensitive(root, key);
    if (item == nullptr) {
        return true;
    }
    if (!cJSON_IsString(item) || item->valuestring == nullptr) {
        errOut = std::string("Field '") + key + "' must be a string";
        return false;
    }
    const size_t len = std::strlen(item->valuestring);
    if (len >= dstSize) {
        errOut = std::string("Field '") + key + "' exceeds maximum length";
        return false;
    }
    std::snprintf(dst, dstSize, "%s", item->valuestring);
    return true;
}

bool applySecretField(const cJSON* root,
                      const char* key,
                      const char* clearKey,
                      char* dst,
                      size_t dstSize,
                      std::string& errOut) {
    const cJSON* clearItem = cJSON_GetObjectItemCaseSensitive(root, clearKey);
    if (clearItem != nullptr && cJSON_IsTrue(clearItem)) {
        dst[0] = '\0';
        return true;
    }

    const cJSON* item = cJSON_GetObjectItemCaseSensitive(root, key);
    if (item == nullptr) {
        return true;
    }
    if (!cJSON_IsString(item) || item->valuestring == nullptr) {
        errOut = std::string("Field '") + key + "' must be a string";
        return false;
    }
    if (item->valuestring[0] == '\0') {
        // Blank password fields preserve the existing stored secret unless explicitly cleared.
        return true;
    }

    const size_t len = std::strlen(item->valuestring);
    if (len >= dstSize) {
        errOut = std::string("Field '") + key + "' exceeds maximum length";
        return false;
    }
    std::snprintf(dst, dstSize, "%s", item->valuestring);
    return true;
}

bool applyIntField(const cJSON* root,
                   const char* key,
                   int64_t minVal,
                   int64_t maxVal,
                   int64_t& outVal,
                   bool& outPresent,
                   std::string& errOut) {
    outPresent = false;
    const cJSON* item = cJSON_GetObjectItemCaseSensitive(root, key);
    if (item == nullptr) {
        return true;
    }
    if (!cJSON_IsNumber(item)) {
        errOut = std::string("Field '") + key + "' must be a number";
        return false;
    }
    const double raw = item->valuedouble;
    if (!std::isfinite(raw) || raw < static_cast<double>(minVal) || raw > static_cast<double>(maxVal)) {
        errOut = std::string("Field '") + key + "' is out of range";
        return false;
    }
    outVal = static_cast<int64_t>(std::llround(raw));
    outPresent = true;
    return true;
}

bool applyConfigPatch(const cJSON* root, miot::core::NodeConfig& cfg, std::string& errOut) {
    if (!applyStringField(root, "node_id", cfg.node_id, sizeof(cfg.node_id), errOut) ||
        !applyStringField(root, "wifi_ssid", cfg.wifi_ssid, sizeof(cfg.wifi_ssid), errOut) ||
        !applyStringField(root, "mqtt_uri", cfg.mqtt_uri, sizeof(cfg.mqtt_uri), errOut) ||
        !applyStringField(root, "mqtt_user", cfg.mqtt_user, sizeof(cfg.mqtt_user), errOut) ||
        !applyStringField(root, "mqtt_base_topic", cfg.mqtt_base_topic, sizeof(cfg.mqtt_base_topic), errOut)) {
        return false;
    }

    if (!applySecretField(root, "wifi_pass", "clear_wifi_pass", cfg.wifi_pass, sizeof(cfg.wifi_pass), errOut) ||
        !applySecretField(root, "ap_password", "clear_ap_password", cfg.ap_password, sizeof(cfg.ap_password), errOut) ||
        !applySecretField(root, "web_admin_pass", "clear_web_admin_pass", cfg.web_admin_pass, sizeof(cfg.web_admin_pass), errOut) ||
        !applySecretField(root, "mqtt_pass", "clear_mqtt_pass", cfg.mqtt_pass, sizeof(cfg.mqtt_pass), errOut)) {
        return false;
    }

    const cJSON* insecureItem = cJSON_GetObjectItemCaseSensitive(root, "mqtt_allow_insecure_tls");
    if (insecureItem != nullptr) {
        if (!cJSON_IsBool(insecureItem)) {
            errOut = "Field 'mqtt_allow_insecure_tls' must be a boolean";
            return false;
        }
        cfg.mqtt_allow_insecure_tls = cJSON_IsTrue(insecureItem);
    }

    int64_t val = 0;
    bool present = false;

    if (!applyIntField(root, "poll_interval_ms", 0, 86400000, val, present, errOut)) {
        return false;
    }
    if (present) {
        cfg.poll_interval_ms = static_cast<uint32_t>(val);
    }

    if (!applyIntField(root, "rs485_baud", 0, 115200, val, present, errOut)) {
        return false;
    }
    if (present) {
        cfg.rs485_baud = static_cast<uint32_t>(val);
    }

    if (!applyIntField(root, "rs485_tx_pin", -1, 39, val, present, errOut)) {
        return false;
    }
    if (present) {
        cfg.rs485_tx_pin = static_cast<int8_t>(val);
    }

    if (!applyIntField(root, "rs485_rx_pin", -1, 39, val, present, errOut)) {
        return false;
    }
    if (present) {
        cfg.rs485_rx_pin = static_cast<int8_t>(val);
    }

    if (!applyIntField(root, "rs485_de_pin", -1, 39, val, present, errOut)) {
        return false;
    }
    if (present) {
        cfg.rs485_de_pin = static_cast<int8_t>(val);
    }

    if (!applyIntField(root, "co2_slave_id", 0, 255, val, present, errOut)) {
        return false;
    }
    if (present) {
        cfg.co2_slave_id = static_cast<uint8_t>(val);
    }

    if (!applyIntField(root, "co2_reg_addr", 0, 65535, val, present, errOut)) {
        return false;
    }
    if (present) {
        cfg.co2_reg_addr = static_cast<uint16_t>(val);
    }

    if (!applyIntField(root, "th_slave_id", 0, 255, val, present, errOut)) {
        return false;
    }
    if (present) {
        cfg.th_slave_id = static_cast<uint8_t>(val);
    }

    return true;
}

constexpr const char kIndexHtml[] = R"rawliteral(<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>miotGarden Node</title>
<style>
:root{--bg:#0f172a;--card:#1e293b;--fg:#e2e8f0;--muted:#94a3b8;--accent:#22c55e;--warn:#f59e0b;--err:#ef4444;--border:#334155}
*{box-sizing:border-box}
body{margin:0;padding:16px;font-family:system-ui,-apple-system,sans-serif;background:var(--bg);color:var(--fg);line-height:1.45}
.wrap{max-width:860px;margin:0 auto;display:grid;gap:16px}
.card{background:var(--card);border:1px solid var(--border);border-radius:10px;padding:16px}
h1,h2{margin:0 0 12px;font-weight:600}
h1{font-size:1.25rem;display:flex;flex-wrap:wrap;gap:8px;align-items:center;justify-content:space-between}
h2{font-size:1rem;color:#cbd5e1;border-bottom:1px solid var(--border);padding-bottom:6px}
.badges{display:flex;flex-wrap:wrap;gap:6px;font-size:.78rem}
.badge{padding:3px 8px;border-radius:999px;background:#334155}
.ok{background:#14532d;color:#86efac}.bad{background:#7f1d1d;color:#fca5a5}
.grid{display:grid;grid-template-columns:repeat(auto-fit,minmax(170px,1fr));gap:10px}
.metric{background:#0f172a;border:1px solid var(--border);border-radius:8px;padding:10px}
.metric .lbl{font-size:.75rem;color:var(--muted)}
.metric .val{font-size:1.35rem;font-weight:700;margin-top:2px}
form{display:grid;gap:10px}
label{display:flex;flex-direction:column;gap:4px;font-size:.82rem;color:#cbd5e1}
input,select{padding:8px 10px;border-radius:6px;border:1px solid var(--border);background:#0f172a;color:var(--fg);font-size:.9rem}
.row{display:flex;flex-wrap:wrap;gap:8px;align-items:center}
.chk{flex-direction:row;align-items:center;gap:6px;font-size:.82rem}
button{padding:9px 14px;border:0;border-radius:6px;background:var(--accent);color:#052e16;font-weight:600;cursor:pointer}
button.sec{background:#334155;color:var(--fg)}
button.danger{background:var(--err);color:#fff}
.msg{font-size:.85rem;min-height:1.2em;color:var(--muted)}
table{width:100%;border-collapse:collapse;font-size:.85rem;margin-top:8px}
th,td{text-align:left;padding:6px 8px;border-bottom:1px solid var(--border)}
</style>
</head>
<body>
<div class="wrap">
  <div class="card">
    <h1><span id="hdrTitle">miotGarden Slave Node</span>
      <span class="badges">
        <span class="badge" id="bAp">AP: --</span>
        <span class="badge" id="bSta">STA: --</span>
        <span class="badge" id="bMqtt">MQTT: --</span>
      </span>
    </h1>
    <div class="grid">
      <div class="metric"><div class="lbl">CO2 (ES-CO2-01)</div><div class="val" id="mCo2">--</div></div>
      <div class="metric"><div class="lbl">Temperature</div><div class="val" id="mTemp">--</div></div>
      <div class="metric"><div class="lbl">Humidity</div><div class="val" id="mHum">--</div></div>
      <div class="metric"><div class="lbl">Uptime / RSSI</div><div class="val" id="mSys">--</div></div>
    </div>
    <div class="row" style="margin-top:10px">
      <button type="button" class="sec" onclick="refreshStatus()">Refresh Status</button>
      <button type="button" class="danger" onclick="rebootNode()">Reboot Node</button>
      <span class="msg" id="statusMsg"></span>
    </div>
  </div>

  <div class="card">
    <h2>Configuration</h2>
    <form id="cfgForm" onsubmit="saveConfig(event)">
      <div class="grid">
        <label>Node ID<input id="node_id" required></label>
        <label>Poll Interval (ms)<input id="poll_interval_ms" type="number" min="1000" max="3600000" required></label>
        <label>Wi-Fi SSID<input id="wifi_ssid"></label>
        <label>Wi-Fi Password<input id="wifi_pass" type="password" autocomplete="new-password"></label>
        <label>SoftAP Password (blank=open)<input id="ap_password" type="password" autocomplete="new-password"></label>
        <label>Web Admin Password<input id="web_admin_pass" type="password" autocomplete="new-password"></label>
        <label>MQTT URI<input id="mqtt_uri" required></label>
        <label>MQTT Base Topic<input id="mqtt_base_topic" required></label>
        <label>MQTT Username<input id="mqtt_user"></label>
        <label>MQTT Password<input id="mqtt_pass" type="password" autocomplete="new-password"></label>
        <label>RS485 Baud<select id="rs485_baud"><option value="2400">2400</option><option value="4800">4800</option><option value="9600">9600</option></select></label>
        <label>RS485 TX Pin<input id="rs485_tx_pin" type="number" min="0" max="39"></label>
        <label>RS485 RX Pin<input id="rs485_rx_pin" type="number" min="0" max="39"></label>
        <label>RS485 DE/RE Pin (-1=auto)<input id="rs485_de_pin" type="number" min="-1" max="39"></label>
        <label>CO2 Slave ID<input id="co2_slave_id" type="number" min="1" max="247"></label>
        <label>CO2 Reg Addr<select id="co2_reg_addr"><option value="2">0x0002 (Default)</option><option value="0">0x0000 (Alt)</option></select></label>
        <label>T/H Slave ID<input id="th_slave_id" type="number" min="1" max="247"></label>
      </div>
      <div class="row">
        <label class="chk"><input id="mqtt_allow_insecure_tls" type="checkbox"> Allow Insecure TLS</label>
        <label class="chk"><input id="clear_wifi_pass" type="checkbox"> Clear Wi-Fi Pass</label>
        <label class="chk"><input id="clear_ap_password" type="checkbox"> Clear AP Pass</label>
        <label class="chk"><input id="clear_web_admin_pass" type="checkbox"> Clear Admin Pass</label>
        <label class="chk"><input id="clear_mqtt_pass" type="checkbox"> Clear MQTT Pass</label>
      </div>
      <div class="row">
        <button type="submit">Save &amp; Apply</button>
        <span class="msg" id="cfgMsg"></span>
      </div>
    </form>
  </div>

  <div class="card">
    <h2>RS485 Modbus Tools</h2>
    <div class="grid">
      <label>Scan Baud<select id="scan_baud"><option value="4800">4800</option><option value="9600">9600</option><option value="2400">2400</option></select></label>
      <label>Min ID<input id="scan_min" type="number" min="1" max="247" value="1"></label>
      <label>Max ID<input id="scan_max" type="number" min="1" max="247" value="16"></label>
    </div>
    <div class="row" style="margin-top:8px">
      <button type="button" onclick="scanBus()">Scan Bus</button>
      <span class="msg" id="scanMsg"></span>
    </div>
    <table id="scanTable" style="display:none">
      <thead><tr><th>Slave ID</th><th>Baud</th><th>Probe Reg</th><th>Sample Raw</th></tr></thead>
      <tbody id="scanBody"></tbody>
    </table>
    <hr style="border:0;border-top:1px solid var(--border);margin:14px 0">
    <div class="grid">
      <label>Current Slave ID<input id="cur_id" type="number" min="1" max="247" value="1"></label>
      <label>New Slave ID<input id="new_id" type="number" min="1" max="247" value="2"></label>
    </div>
    <div class="row" style="margin-top:8px">
      <button type="button" class="sec" onclick="setSlaveId()">Change Slave ID (0x07D0)</button>
      <span class="msg" id="idMsg"></span>
    </div>
  </div>
</div>
<script>
const $=id=>document.getElementById(id);
function setBadge(el,txt,ok){el.textContent=txt;el.className='badge '+(ok===true?'ok':ok===false?'bad':'');}
async function api(url,opt){const r=await fetch(url,opt);const d=await r.json();if(!r.ok)throw new Error(d.error||('HTTP '+r.status));return d;}
async function refreshStatus(){
  try{
    const s=await api('/api/status');
    $('hdrTitle').textContent=s.node_id+' (v'+s.fw_version+')';
    setBadge($('bAp'),s.wifi.ap_active?('AP '+s.wifi.ap_ip+' ('+s.wifi.ap_clients+' cli, '+s.wifi.ap_remaining_s+'s)'):'AP Off',s.wifi.ap_active);
    setBadge($('bSta'),s.wifi.sta_connected?('STA '+s.wifi.sta_ip):'STA Disconnected',s.wifi.sta_connected);
    setBadge($('bMqtt'),s.mqtt_connected?'MQTT Connected':'MQTT Offline',s.mqtt_connected);
    $('mCo2').textContent=s.sensors.co2_valid?(s.sensors.co2_ppm+' ppm'):'N/A';
    $('mTemp').textContent=s.sensors.th_valid?(s.sensors.temperature_c.toFixed(1)+' °C'):'N/A';
    $('mHum').textContent=s.sensors.th_valid?(s.sensors.humidity_rh.toFixed(1)+' %'):'N/A';
    $('mSys').textContent=s.uptime_s+'s / '+s.wifi.rssi+' dBm';
    $('statusMsg').textContent='';
  }catch(e){$('statusMsg').textContent=e.message;}
}
function setSecretHint(id,has){$(id).value='';$(id).placeholder=has?'(set - blank keeps existing)':'(not set)';}
async function loadConfig(){
  try{
    const c=await api('/api/config');
    for(const k of ['node_id','poll_interval_ms','wifi_ssid','mqtt_uri','mqtt_base_topic','mqtt_user','rs485_baud','rs485_tx_pin','rs485_rx_pin','rs485_de_pin','co2_slave_id','co2_reg_addr','th_slave_id'])$(k).value=c[k];
    $('mqtt_allow_insecure_tls').checked=!!c.mqtt_allow_insecure_tls;
    setSecretHint('wifi_pass',c.has_wifi_pass);
    setSecretHint('ap_password',c.has_ap_password);
    setSecretHint('web_admin_pass',c.has_web_admin_pass);
    setSecretHint('mqtt_pass',c.has_mqtt_pass);
  }catch(e){$('cfgMsg').textContent='Load failed: '+e.message;}
}
async function saveConfig(ev){
  ev.preventDefault();$('cfgMsg').textContent='Saving...';
  const payload={
    node_id:$('node_id').value.trim(),
    poll_interval_ms:Number($('poll_interval_ms').value),
    wifi_ssid:$('wifi_ssid').value,
    wifi_pass:$('wifi_pass').value,
    ap_password:$('ap_password').value,
    web_admin_pass:$('web_admin_pass').value,
    mqtt_uri:$('mqtt_uri').value.trim(),
    mqtt_base_topic:$('mqtt_base_topic').value.trim(),
    mqtt_user:$('mqtt_user').value,
    mqtt_pass:$('mqtt_pass').value,
    mqtt_allow_insecure_tls:$('mqtt_allow_insecure_tls').checked,
    rs485_baud:Number($('rs485_baud').value),
    rs485_tx_pin:Number($('rs485_tx_pin').value),
    rs485_rx_pin:Number($('rs485_rx_pin').value),
    rs485_de_pin:Number($('rs485_de_pin').value),
    co2_slave_id:Number($('co2_slave_id').value),
    co2_reg_addr:Number($('co2_reg_addr').value),
    th_slave_id:Number($('th_slave_id').value),
    clear_wifi_pass:$('clear_wifi_pass').checked,
    clear_ap_password:$('clear_ap_password').checked,
    clear_web_admin_pass:$('clear_web_admin_pass').checked,
    clear_mqtt_pass:$('clear_mqtt_pass').checked
  };
  try{
    const r=await api('/api/config',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(payload)});
    $('cfgMsg').textContent=r.message||'Saved';
    for(const k of ['clear_wifi_pass','clear_ap_password','clear_web_admin_pass','clear_mqtt_pass'])$(k).checked=false;
    loadConfig();refreshStatus();
  }catch(e){$('cfgMsg').textContent=e.message;}
}
async function scanBus(){
  $('scanMsg').textContent='Scanning...';$('scanTable').style.display='none';
  try{
    const d=await api('/api/modbus/scan',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({baud:Number($('scan_baud').value),min_id:Number($('scan_min').value),max_id:Number($('scan_max').value)})});
    const tb=$('scanBody');tb.innerHTML='';
    for(const h of d.hits){
      const tr=document.createElement('tr');
      for(const v of [h.slave_id,h.baud,'0x'+h.probe_reg.toString(16).padStart(4,'0'),h.sample_value]){const td=document.createElement('td');td.textContent=v;tr.appendChild(td);}
      tb.appendChild(tr);
    }
    $('scanTable').style.display=d.hits.length?'table':'none';
    $('scanMsg').textContent='Found '+d.hits.length+' device(s)';
  }catch(e){$('scanMsg').textContent=e.message;}
}
async function setSlaveId(){
  $('idMsg').textContent='Updating...';
  try{
    const d=await api('/api/modbus/set-id',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({current_id:Number($('cur_id').value),new_id:Number($('new_id').value)})});
    $('idMsg').textContent=d.message||'Slave ID updated';
  }catch(e){$('idMsg').textContent=e.message;}
}
async function rebootNode(){
  if(!confirm('Reboot ESP32 node now?'))return;
  try{const d=await api('/api/reboot',{method:'POST'});$('statusMsg').textContent=d.message;}
  catch(e){$('statusMsg').textContent=e.message;}
}
loadConfig();refreshStatus();setInterval(refreshStatus,5000);
</script>
</body>
</html>
)rawliteral";

}  // namespace

WebPortal::~WebPortal() {
    stop();
}

bool WebPortal::begin(const WebPortalDeps& deps, const miot::core::NodeConfig& initialConfig) {
    if (server_ != nullptr) {
        return true;
    }

    deps_ = deps;
    cachedConfig_ = initialConfig;

    mutex_ = xSemaphoreCreateMutex();
    if (mutex_ == nullptr) {
        ESP_LOGE(kTag, "Failed to create WebPortal mutex");
        return false;
    }

    esp_timer_create_args_t rebootArgs{};
    rebootArgs.callback = &WebPortal::rebootTimerCallback;
    rebootArgs.arg = nullptr;
    rebootArgs.name = "portal_reboot";
    if (esp_timer_create(&rebootArgs, &rebootTimer_) != ESP_OK) {
        ESP_LOGE(kTag, "Failed to create reboot timer");
        stop();
        return false;
    }

    httpd_config_t config = HTTPD_DEFAULT_CONFIG();
    config.server_port = kHttpPort;
    config.stack_size = kHttpStackBytes;
    config.max_uri_handlers = kMaxUriHandlers;
    config.lru_purge_enable = true;

    const esp_err_t err = httpd_start(&server_, &config);
    if (err != ESP_OK) {
        ESP_LOGE(kTag, "httpd_start failed: %s", esp_err_to_name(err));
        stop();
        return false;
    }

    const bool registered =
        registerUri("/", HTTP_GET, &WebPortal::handleIndexGet) &&
        registerUri("/api/status", HTTP_GET, &WebPortal::handleStatusGet) &&
        registerUri("/api/config", HTTP_GET, &WebPortal::handleConfigGet) &&
        registerUri("/api/config", HTTP_POST, &WebPortal::handleConfigPost) &&
        registerUri("/api/modbus/scan", HTTP_POST, &WebPortal::handleModbusScanPost) &&
        registerUri("/api/modbus/set-id", HTTP_POST, &WebPortal::handleModbusSetIdPost) &&
        registerUri("/api/reboot", HTTP_POST, &WebPortal::handleRebootPost);

    if (!registered) {
        ESP_LOGE(kTag, "Failed to register one or more URI handlers");
        stop();
        return false;
    }

    ESP_LOGI(kTag, "WebPortal listening on HTTP port %u", static_cast<unsigned>(kHttpPort));
    return true;
}

void WebPortal::stop() {
    if (server_ != nullptr) {
        httpd_stop(server_);
        server_ = nullptr;
    }

    if (rebootTimer_ != nullptr) {
        esp_timer_stop(rebootTimer_);
        esp_timer_delete(rebootTimer_);
        rebootTimer_ = nullptr;
    }

    if (mutex_ != nullptr) {
        vSemaphoreDelete(mutex_);
        mutex_ = nullptr;
    }
}

void WebPortal::updateCachedConfig(const miot::core::NodeConfig& cfg) {
    ScopedMutex lock(mutex_);
    if (lock.isAcquired()) {
        cachedConfig_ = cfg;
    }
}

miot::core::NodeConfig WebPortal::getConfigCopy() const {
    miot::core::NodeConfig copy{};
    ScopedMutex lock(mutex_);
    if (lock.isAcquired()) {
        copy = cachedConfig_;
    }
    return copy;
}

bool WebPortal::registerUri(const char* uri,
                            httpd_method_t method,
                            esp_err_t (*handler)(httpd_req_t*)) {
    httpd_uri_t uriCfg{};
    uriCfg.uri = uri;
    uriCfg.method = method;
    uriCfg.handler = handler;
    uriCfg.user_ctx = this;
    return httpd_register_uri_handler(server_, &uriCfg) == ESP_OK;
}

bool WebPortal::authorizeRequest(httpd_req_t* req) {
    const miot::core::NodeConfig cfg = getConfigCopy();
    if (cfg.web_admin_pass[0] == '\0') {
        return true;
    }

    const size_t hdrLen = httpd_req_get_hdr_value_len(req, "Authorization");
    if (hdrLen > kBasicPrefixLen && hdrLen <= kMaxAuthHeaderBytes) {
        std::vector<char> hdrBuf(hdrLen + 1U, '\0');
        if (httpd_req_get_hdr_value_str(req, "Authorization", hdrBuf.data(), hdrBuf.size()) == ESP_OK &&
            std::strncmp(hdrBuf.data(), kBasicPrefix, kBasicPrefixLen) == 0) {
            const char* b64 = hdrBuf.data() + kBasicPrefixLen;
            const size_t b64Len = std::strlen(b64);
            std::vector<unsigned char> decoded(b64Len + 4U, 0U);
            size_t decodedLen = 0U;

            if (mbedtls_base64_decode(decoded.data(),
                                      decoded.size() - 1U,
                                      &decodedLen,
                                      reinterpret_cast<const unsigned char*>(b64),
                                      b64Len) == 0) {
                const char* decodedStr = reinterpret_cast<const char*>(decoded.data());
                const void* colonPtr = std::memchr(decodedStr, ':', decodedLen);
                if (colonPtr != nullptr) {
                    const char* passStart = static_cast<const char*>(colonPtr) + 1;
                    const size_t passLen =
                        decodedLen - static_cast<size_t>(passStart - decodedStr);
                    const size_t expectedLen = std::strlen(cfg.web_admin_pass);
                    if (constantTimeEquals(passStart, passLen, cfg.web_admin_pass, expectedLen)) {
                        return true;
                    }
                }
            }
        }
    }

    httpd_resp_set_hdr(req, "WWW-Authenticate", "Basic realm=\"miotGarden\"");
    sendErrorJson(req, kStatus401, "Unauthorized");
    return false;
}

esp_err_t WebPortal::handleIndexGet(httpd_req_t* req) {
    auto* self = static_cast<WebPortal*>(req->user_ctx);
    if (self == nullptr) {
        return ESP_FAIL;
    }
    if (!self->authorizeRequest(req)) {
        return ESP_OK;
    }
    httpd_resp_set_type(req, "text/html; charset=utf-8");
    httpd_resp_set_hdr(req, "Cache-Control", "no-store");
    return httpd_resp_send(req, kIndexHtml, HTTPD_RESP_USE_STRLEN);
}

esp_err_t WebPortal::handleStatusGet(httpd_req_t* req) {
    auto* self = static_cast<WebPortal*>(req->user_ctx);
    return (self != nullptr && self->authorizeRequest(req)) ? self->onStatusGet(req) : ESP_OK;
}

esp_err_t WebPortal::handleConfigGet(httpd_req_t* req) {
    auto* self = static_cast<WebPortal*>(req->user_ctx);
    return (self != nullptr && self->authorizeRequest(req)) ? self->onConfigGet(req) : ESP_OK;
}

esp_err_t WebPortal::handleConfigPost(httpd_req_t* req) {
    auto* self = static_cast<WebPortal*>(req->user_ctx);
    return (self != nullptr && self->authorizeRequest(req)) ? self->onConfigPost(req) : ESP_OK;
}

esp_err_t WebPortal::handleModbusScanPost(httpd_req_t* req) {
    auto* self = static_cast<WebPortal*>(req->user_ctx);
    return (self != nullptr && self->authorizeRequest(req)) ? self->onModbusScanPost(req) : ESP_OK;
}

esp_err_t WebPortal::handleModbusSetIdPost(httpd_req_t* req) {
    auto* self = static_cast<WebPortal*>(req->user_ctx);
    return (self != nullptr && self->authorizeRequest(req)) ? self->onModbusSetIdPost(req) : ESP_OK;
}

esp_err_t WebPortal::handleRebootPost(httpd_req_t* req) {
    auto* self = static_cast<WebPortal*>(req->user_ctx);
    return (self != nullptr && self->authorizeRequest(req)) ? self->onRebootPost(req) : ESP_OK;
}

esp_err_t WebPortal::onStatusGet(httpd_req_t* req) {
    const miot::core::NodeConfig cfg = getConfigCopy();
    const WifiStatus wifi =
        (deps_.wifi_provisioner != nullptr) ? deps_.wifi_provisioner->getStatus() : WifiStatus{};
    const miot::sensors::SensorReadings readings =
        deps_.get_readings ? deps_.get_readings() : miot::sensors::SensorReadings{};
    const bool mqttConnected =
        deps_.is_mqtt_connected ? deps_.is_mqtt_connected() : false;
    const uint32_t uptimeS =
        static_cast<uint32_t>(static_cast<uint64_t>(esp_timer_get_time()) / kUsPerSecond);

    cJSON* root = cJSON_CreateObject();
    cJSON* wifiObj = cJSON_CreateObject();
    cJSON* sensorObj = cJSON_CreateObject();
    if (root == nullptr || wifiObj == nullptr || sensorObj == nullptr) {
        cJSON_Delete(root);
        cJSON_Delete(wifiObj);
        cJSON_Delete(sensorObj);
        return sendErrorJson(req, kStatus500, "Out of memory");
    }

    cJSON_AddStringToObject(root, "node_id", cfg.node_id);
    cJSON_AddStringToObject(root, "fw_version", FW_VERSION);
    cJSON_AddNumberToObject(root, "uptime_s", static_cast<double>(uptimeS));
    cJSON_AddBoolToObject(root, "mqtt_connected", mqttConnected);

    cJSON_AddBoolToObject(wifiObj, "ap_active", wifi.ap_active);
    cJSON_AddNumberToObject(wifiObj, "ap_clients", static_cast<double>(wifi.ap_clients));
    cJSON_AddNumberToObject(wifiObj, "ap_remaining_s", static_cast<double>(wifi.ap_remaining_s));
    cJSON_AddStringToObject(wifiObj, "ap_ssid", wifi.ap_ssid.c_str());
    cJSON_AddStringToObject(wifiObj, "ap_ip", wifi.ap_ip.c_str());
    cJSON_AddBoolToObject(wifiObj, "sta_connected", wifi.sta_connected);
    cJSON_AddStringToObject(wifiObj, "sta_ip", wifi.sta_ip.c_str());
    cJSON_AddNumberToObject(wifiObj, "rssi", static_cast<double>(wifi.rssi));
    cJSON_AddItemToObject(root, "wifi", wifiObj);

    cJSON_AddNumberToObject(sensorObj, "co2_ppm", static_cast<double>(readings.co2_ppm));
    cJSON_AddBoolToObject(sensorObj, "co2_valid", readings.co2_valid);
    cJSON_AddNumberToObject(sensorObj, "temperature_c", static_cast<double>(readings.temperature_c));
    cJSON_AddNumberToObject(sensorObj, "humidity_rh", static_cast<double>(readings.humidity_rh));
    cJSON_AddBoolToObject(sensorObj, "th_valid", readings.th_valid);
    cJSON_AddItemToObject(root, "sensors", sensorObj);

    return sendJsonObject(req, kStatus200, root);
}

esp_err_t WebPortal::onConfigGet(httpd_req_t* req) {
    const miot::core::NodeConfig cfg = getConfigCopy();
    cJSON* root = cJSON_CreateObject();
    if (root == nullptr) {
        return sendErrorJson(req, kStatus500, "Out of memory");
    }

    cJSON_AddStringToObject(root, "node_id", cfg.node_id);
    cJSON_AddStringToObject(root, "wifi_ssid", cfg.wifi_ssid);
    cJSON_AddBoolToObject(root, "has_wifi_pass", cfg.wifi_pass[0] != '\0');
    cJSON_AddBoolToObject(root, "has_ap_password", cfg.ap_password[0] != '\0');
    cJSON_AddBoolToObject(root, "has_web_admin_pass", cfg.web_admin_pass[0] != '\0');

    cJSON_AddStringToObject(root, "mqtt_uri", cfg.mqtt_uri);
    cJSON_AddStringToObject(root, "mqtt_user", cfg.mqtt_user);
    cJSON_AddBoolToObject(root, "has_mqtt_pass", cfg.mqtt_pass[0] != '\0');
    cJSON_AddStringToObject(root, "mqtt_base_topic", cfg.mqtt_base_topic);
    cJSON_AddBoolToObject(root, "mqtt_allow_insecure_tls", cfg.mqtt_allow_insecure_tls);

    cJSON_AddNumberToObject(root, "poll_interval_ms", static_cast<double>(cfg.poll_interval_ms));
    cJSON_AddNumberToObject(root, "rs485_baud", static_cast<double>(cfg.rs485_baud));
    cJSON_AddNumberToObject(root, "rs485_tx_pin", static_cast<double>(cfg.rs485_tx_pin));
    cJSON_AddNumberToObject(root, "rs485_rx_pin", static_cast<double>(cfg.rs485_rx_pin));
    cJSON_AddNumberToObject(root, "rs485_de_pin", static_cast<double>(cfg.rs485_de_pin));
    cJSON_AddNumberToObject(root, "co2_slave_id", static_cast<double>(cfg.co2_slave_id));
    cJSON_AddNumberToObject(root, "co2_reg_addr", static_cast<double>(cfg.co2_reg_addr));
    cJSON_AddNumberToObject(root, "th_slave_id", static_cast<double>(cfg.th_slave_id));

    return sendJsonObject(req, kStatus200, root);
}

esp_err_t WebPortal::onConfigPost(httpd_req_t* req) {
    if (deps_.config_store == nullptr) {
        return sendErrorJson(req, kStatus500, "ConfigStore unavailable");
    }

    std::string body;
    const char* errStatus = kStatus400;
    const char* readErr = nullptr;
    if (!readRequestBody(req, body, errStatus, readErr)) {
        return sendErrorJson(req, errStatus, readErr);
    }

    cJSON* root = cJSON_Parse(body.c_str());
    if (root == nullptr || !cJSON_IsObject(root)) {
        cJSON_Delete(root);
        return sendErrorJson(req, kStatus400, "Invalid JSON payload");
    }

    miot::core::NodeConfig updated = getConfigCopy();
    std::string errMsg;
    const bool patched = applyConfigPatch(root, updated, errMsg);
    cJSON_Delete(root);

    if (!patched) {
        return sendErrorJson(req, kStatus400, errMsg.c_str());
    }

    if (!deps_.config_store->save(updated, errMsg)) {
        return sendErrorJson(req, kStatus400, errMsg.c_str());
    }

    updateCachedConfig(updated);

    if (deps_.wifi_provisioner != nullptr) {
        deps_.wifi_provisioner->applyConfig(updated);
    }
    if (deps_.on_config_updated) {
        deps_.on_config_updated(updated);
    }

    cJSON* resp = cJSON_CreateObject();
    if (resp == nullptr) {
        return sendJsonResponse(req, kStatus200, "{\"ok\":true,\"message\":\"Configuration saved\"}");
    }
    cJSON_AddBoolToObject(resp, "ok", true);
    cJSON_AddStringToObject(resp, "message", "Configuration saved and applied");
    return sendJsonObject(req, kStatus200, resp);
}

esp_err_t WebPortal::onModbusScanPost(httpd_req_t* req) {
    if (deps_.modbus_provisioner == nullptr) {
        return sendErrorJson(req, kStatus503, "Modbus bus unavailable (mock mode)");
    }

    std::string body;
    const char* errStatus = kStatus400;
    const char* readErr = nullptr;
    if (!readRequestBody(req, body, errStatus, readErr)) {
        return sendErrorJson(req, errStatus, readErr);
    }

    cJSON* root = cJSON_Parse(body.c_str());
    if (root == nullptr || !cJSON_IsObject(root)) {
        cJSON_Delete(root);
        return sendErrorJson(req, kStatus400, "Invalid JSON payload");
    }

    int64_t baudVal = static_cast<int64_t>(miot::core::kDefaultRs485Baud);
    int64_t minIdVal = static_cast<int64_t>(kDefaultScanMinId);
    int64_t maxIdVal = static_cast<int64_t>(kDefaultScanMaxId);
    bool unusedPresent = false;
    std::string errMsg;

    const bool ok =
        applyIntField(root, "baud", 2400, 9600, baudVal, unusedPresent, errMsg) &&
        applyIntField(root, "min_id", miot::core::kMinModbusSlaveId, miot::core::kMaxModbusSlaveId, minIdVal, unusedPresent, errMsg) &&
        applyIntField(root, "max_id", miot::core::kMinModbusSlaveId, miot::core::kMaxModbusSlaveId, maxIdVal, unusedPresent, errMsg);
    cJSON_Delete(root);

    if (!ok) {
        return sendErrorJson(req, kStatus400, errMsg.c_str());
    }

    const uint32_t baud = static_cast<uint32_t>(baudVal);
    if (!miot::core::isSupportedRs485Baud(baud)) {
        return sendErrorJson(req, kStatus400, "baud must be 2400, 4800, or 9600");
    }

    const uint8_t minId = static_cast<uint8_t>(minIdVal);
    const uint8_t maxId = static_cast<uint8_t>(maxIdVal);
    if (minId > maxId) {
        return sendErrorJson(req, kStatus400, "min_id must be <= max_id");
    }

    const std::vector<miot::sensors::ScanHit> hits =
        deps_.modbus_provisioner->scanBus(baud, minId, maxId);

    cJSON* resp = cJSON_CreateObject();
    cJSON* hitsArr = cJSON_CreateArray();
    if (resp == nullptr || hitsArr == nullptr) {
        cJSON_Delete(resp);
        cJSON_Delete(hitsArr);
        return sendErrorJson(req, kStatus500, "Out of memory");
    }

    for (const auto& hit : hits) {
        cJSON* item = cJSON_CreateObject();
        if (item == nullptr) {
            continue;
        }
        cJSON_AddNumberToObject(item, "slave_id", static_cast<double>(hit.slaveId));
        cJSON_AddNumberToObject(item, "baud", static_cast<double>(hit.baud));
        cJSON_AddNumberToObject(item, "probe_reg", static_cast<double>(hit.probeReg));
        cJSON_AddNumberToObject(item, "sample_value", static_cast<double>(hit.sampleValue));
        cJSON_AddItemToArray(hitsArr, item);
    }

    cJSON_AddBoolToObject(resp, "ok", true);
    cJSON_AddItemToObject(resp, "hits", hitsArr);
    return sendJsonObject(req, kStatus200, resp);
}

esp_err_t WebPortal::onModbusSetIdPost(httpd_req_t* req) {
    if (deps_.modbus_provisioner == nullptr) {
        return sendErrorJson(req, kStatus503, "Modbus bus unavailable (mock mode)");
    }

    std::string body;
    const char* errStatus = kStatus400;
    const char* readErr = nullptr;
    if (!readRequestBody(req, body, errStatus, readErr)) {
        return sendErrorJson(req, errStatus, readErr);
    }

    cJSON* root = cJSON_Parse(body.c_str());
    if (root == nullptr || !cJSON_IsObject(root)) {
        cJSON_Delete(root);
        return sendErrorJson(req, kStatus400, "Invalid JSON payload");
    }

    int64_t currentIdVal = 0;
    int64_t newIdVal = 0;
    bool hasCurrent = false;
    bool hasNew = false;
    std::string errMsg;

    const bool ok =
        applyIntField(root, "current_id", miot::core::kMinModbusSlaveId, miot::core::kMaxModbusSlaveId, currentIdVal, hasCurrent, errMsg) &&
        applyIntField(root, "new_id", miot::core::kMinModbusSlaveId, miot::core::kMaxModbusSlaveId, newIdVal, hasNew, errMsg);
    cJSON_Delete(root);

    if (!ok || !hasCurrent || !hasNew) {
        return sendErrorJson(req, kStatus400, !ok ? errMsg.c_str() : "current_id and new_id are required");
    }

    const uint8_t currentId = static_cast<uint8_t>(currentIdVal);
    const uint8_t newId = static_cast<uint8_t>(newIdVal);
    if (!deps_.modbus_provisioner->changeSlaveId(currentId, newId)) {
        return sendErrorJson(req, kStatus502, "Modbus FC06 write to 0x07D0 failed");
    }

    cJSON* resp = cJSON_CreateObject();
    if (resp == nullptr) {
        return sendJsonResponse(req, kStatus200, "{\"ok\":true,\"message\":\"Slave ID updated\"}");
    }
    cJSON_AddBoolToObject(resp, "ok", true);
    cJSON_AddStringToObject(resp, "message", "Slave ID updated (power-cycle sensor if required)");
    return sendJsonObject(req, kStatus200, resp);
}

esp_err_t WebPortal::onRebootPost(httpd_req_t* req) {
    if (rebootTimer_ != nullptr) {
        esp_timer_stop(rebootTimer_);
        esp_timer_start_once(rebootTimer_, kRebootDelayUs);
    }
    return sendJsonResponse(req, kStatus200, "{\"ok\":true,\"message\":\"Rebooting in 500ms\"}");
}

void WebPortal::rebootTimerCallback(void* arg) {
    (void)arg;
    ESP_LOGI(kTag, "Rebooting device as requested via WebPortal");
    esp_restart();
}

}  // namespace miot::services
