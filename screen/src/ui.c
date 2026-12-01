/**
 * @file ui.c
 * @brief Smart Garden Display UI Implementation for ESP32-3248S035R (LVGL 9).
 * Features Temperature Line Chart (90s), Humidity Gauge, CO2 ppm Gauge, and Alert Log Box in English.
 */

#include "ui.h"
#include "ui_theme.h"
#include "mqtt_receiver.h"
#include <stdio.h>
#include <string.h>
#include <math.h>
#include <time.h>

// -- Widget References -------------------------------------------------
static lv_obj_t *chart_temp = NULL;
static lv_chart_series_t *ser_temp = NULL;
static lv_obj_t *lbl_temp_val = NULL;

static lv_obj_t *arc_humidity = NULL;
static lv_obj_t *lbl_hum_val = NULL;

static lv_obj_t *arc_co2 = NULL;
static lv_obj_t *lbl_co2_val = NULL;

static lv_obj_t *lbl_alert_rows[MAX_RECENT_ALERTS];
static lv_obj_t *lbl_conn_status = NULL;
static lv_obj_t *lbl_clock = NULL;

// -- Internal State ----------------------------------------------------
static float    s_latest_temp = 25.0f;
static float    s_latest_hum = 50.0f;
static uint16_t s_latest_co2 = 400;
static bool     s_has_received_packet = false;
static uint32_t s_last_packet_millis = 0;

static GardenAlert s_recent_alerts[MAX_RECENT_ALERTS];
static uint8_t s_alert_count = 0;

// -- Common Styles -----------------------------------------------------
static lv_style_t style_card;
static lv_style_t style_chart_bg;

static void styles_init(void)
{
    lv_style_init(&style_card);
    lv_style_set_bg_color(&style_card, COL_CARD_BG);
    lv_style_set_bg_opa(&style_card, LV_OPA_COVER);
    lv_style_set_border_color(&style_card, COL_CARD_BORDER);
    lv_style_set_border_width(&style_card, 1);
    lv_style_set_radius(&style_card, WIDGET_RADIUS);
    lv_style_set_pad_all(&style_card, 8);

    lv_style_init(&style_chart_bg);
    lv_style_set_bg_color(&style_chart_bg, COL_SCREEN_BG);
    lv_style_set_bg_opa(&style_chart_bg, LV_OPA_COVER);
    lv_style_set_border_color(&style_chart_bg, COL_CARD_BORDER);
    lv_style_set_border_width(&style_chart_bg, 1);
    lv_style_set_radius(&style_chart_bg, 10);
    lv_style_set_line_color(&style_chart_bg, COL_CARD_BORDER);
}

// -- Build Temperature Card (3/5 Screen Width) -------------------------
static void build_temp_card(lv_obj_t *parent)
{
    lv_obj_t *card = lv_obj_create(parent);
    lv_obj_set_size(card, 274, 154);
    lv_obj_add_style(card, &style_card, 0);
    lv_obj_set_flex_flow(card, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(card, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_scrollable(card, false);

    // Top Header: Icon + Title + Current Value
    lv_obj_t *header = lv_obj_create(card);
    lv_obj_set_size(header, 258, 26);
    lv_obj_set_style_bg_opa(header, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(header, 0, 0);
    lv_obj_set_style_pad_all(header, 0, 0);
    lv_obj_set_flex_flow(header, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(header, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_scrollable(header, false);

    lv_obj_t *lbl_title = lv_label_create(header);
    lv_label_set_text(lbl_title, LV_SYMBOL_CHARGE " TEMPERATURE");
    lv_obj_set_style_text_color(lbl_title, COL_CYAN, 0);
    lv_obj_set_style_text_font(lbl_title, &lv_font_montserrat_12, 0);

    lbl_temp_val = lv_label_create(header);
    lv_label_set_text(lbl_temp_val, "--.- °C");
    lv_obj_set_style_text_color(lbl_temp_val, COL_TEXT_LIGHT, 0);
    lv_obj_set_style_text_font(lbl_temp_val, &lv_font_montserrat_16, 0);

    // Line Chart: 90 seconds history
    chart_temp = lv_chart_create(card);
    lv_obj_set_size(chart_temp, 258, 102);
    lv_obj_add_style(chart_temp, &style_chart_bg, 0);
    lv_chart_set_type(chart_temp, LV_CHART_TYPE_LINE);
    lv_chart_set_update_mode(chart_temp, LV_CHART_UPDATE_MODE_SHIFT);
    lv_chart_set_point_count(chart_temp, CHART_HISTORY_SECS);
    lv_chart_set_axis_range(chart_temp, LV_CHART_AXIS_PRIMARY_Y, 15, 45); // 15°C to 45°C
    lv_chart_set_div_line_count(chart_temp, 3, 5);
    lv_obj_set_style_size(chart_temp, 0, 0, LV_PART_INDICATOR);

    ser_temp = lv_chart_add_series(chart_temp, COL_CYAN, LV_CHART_AXIS_PRIMARY_Y);
    lv_chart_set_all_values(chart_temp, ser_temp, LV_CHART_POINT_NONE);
}

// -- Build Humidity Card (1/5 Screen Width) ----------------------------
static void build_humidity_card(lv_obj_t *parent)
{
    lv_obj_t *card = lv_obj_create(parent);
    lv_obj_set_size(card, 93, 154);
    lv_obj_add_style(card, &style_card, 0);
    lv_obj_set_flex_flow(card, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(card, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_scrollable(card, false);

    // Header: Icon + Title
    lv_obj_t *lbl_title = lv_label_create(card);
    lv_label_set_text(lbl_title, LV_SYMBOL_TINT " HUMIDITY");
    lv_obj_set_style_text_color(lbl_title, COL_AQUAMARINE, 0);
    lv_obj_set_style_text_font(lbl_title, &lv_font_montserrat_12, 0);

    // Arc Gauge (76x76)
    arc_humidity = lv_arc_create(card);
    lv_obj_set_size(arc_humidity, 76, 76);
    lv_arc_set_range(arc_humidity, 0, 100);
    lv_arc_set_value(arc_humidity, 0);
    lv_arc_set_bg_angles(arc_humidity, 135, 45);
    lv_obj_remove_style(arc_humidity, NULL, LV_PART_KNOB);
    lv_obj_set_clickable(arc_humidity, false);

    lv_obj_set_style_arc_color(arc_humidity, COL_DEEP_BLUE, LV_PART_MAIN);
    lv_obj_set_style_arc_width(arc_humidity, 6, LV_PART_MAIN);
    lv_obj_set_style_arc_color(arc_humidity, COL_AQUAMARINE, LV_PART_INDICATOR);
    lv_obj_set_style_arc_width(arc_humidity, 6, LV_PART_INDICATOR);

    // Centered percentage label
    lbl_hum_val = lv_label_create(arc_humidity);
    lv_label_set_text(lbl_hum_val, "-- %");
    lv_obj_set_style_text_color(lbl_hum_val, COL_TEXT_LIGHT, 0);
    lv_obj_set_style_text_font(lbl_hum_val, &lv_font_montserrat_14, 0);
    lv_obj_center(lbl_hum_val);

    // Sub-title
    lv_obj_t *lbl_sub = lv_label_create(card);
    lv_label_set_text(lbl_sub, "SHT40 (RH)");
    lv_obj_set_style_text_color(lbl_sub, COL_TEXT_MUTED, 0);
    lv_obj_set_style_text_font(lbl_sub, &lv_font_montserrat_12, 0);
}

// -- Build CO2 Card (1/5 Screen Width, Unit ppm) -----------------------
static void build_co2_card(lv_obj_t *parent)
{
    lv_obj_t *card = lv_obj_create(parent);
    lv_obj_set_size(card, 93, 154);
    lv_obj_add_style(card, &style_card, 0);
    lv_obj_set_flex_flow(card, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(card, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_scrollable(card, false);

    // Header: Icon + Title
    lv_obj_t *lbl_title = lv_label_create(card);
    lv_label_set_text(lbl_title, LV_SYMBOL_REFRESH " CO2");
    lv_obj_set_style_text_color(lbl_title, COL_SKY_BLUE, 0);
    lv_obj_set_style_text_font(lbl_title, &lv_font_montserrat_12, 0);

    // Arc Gauge (76x76, Range 0..2000 ppm)
    arc_co2 = lv_arc_create(card);
    lv_obj_set_size(arc_co2, 76, 76);
    lv_arc_set_range(arc_co2, CO2_MIN_PPM, CO2_MAX_PPM);
    lv_arc_set_value(arc_co2, 0);
    lv_arc_set_bg_angles(arc_co2, 135, 45);
    lv_obj_remove_style(arc_co2, NULL, LV_PART_KNOB);
    lv_obj_set_clickable(arc_co2, false);

    lv_obj_set_style_arc_color(arc_co2, COL_DEEP_BLUE, LV_PART_MAIN);
    lv_obj_set_style_arc_width(arc_co2, 6, LV_PART_MAIN);
    lv_obj_set_style_arc_color(arc_co2, COL_SKY_BLUE, LV_PART_INDICATOR);
    lv_obj_set_style_arc_width(arc_co2, 6, LV_PART_INDICATOR);

    // Centered ppm readout label
    lbl_co2_val = lv_label_create(arc_co2);
    lv_label_set_text(lbl_co2_val, "--\nppm");
    lv_obj_set_style_text_align(lbl_co2_val, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_color(lbl_co2_val, COL_TEXT_LIGHT, 0);
    lv_obj_set_style_text_font(lbl_co2_val, &lv_font_montserrat_12, 0);
    lv_obj_center(lbl_co2_val);

    // Sub-title
    lv_obj_t *lbl_sub = lv_label_create(card);
    lv_label_set_text(lbl_sub, "ES-CO2-01");
    lv_obj_set_style_text_color(lbl_sub, COL_TEXT_MUTED, 0);
    lv_obj_set_style_text_font(lbl_sub, &lv_font_montserrat_12, 0);
}

// -- Build Alert Log Box (Lower Half - Full Width) ---------------------
static void build_alert_card(lv_obj_t *parent)
{
    lv_obj_t *card = lv_obj_create(parent);
    lv_obj_set_size(card, 472, 154);
    lv_obj_add_style(card, &style_card, 0);
    lv_obj_set_flex_flow(card, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(card, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
    lv_obj_set_style_pad_row(card, 4, 0);
    lv_obj_set_scrollable(card, false);

    // Header: Title Left + Live Connection Diagnostics Right
    lv_obj_t *header = lv_obj_create(card);
    lv_obj_set_size(header, 456, 22);
    lv_obj_set_style_bg_opa(header, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(header, 0, 0);
    lv_obj_set_style_pad_all(header, 0, 0);
    lv_obj_set_flex_flow(header, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(header, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_scrollable(header, false);

    lv_obj_t *lbl_title = lv_label_create(header);
    lv_label_set_text(lbl_title, LV_SYMBOL_WARNING " SYSTEM ALERT LOG");
    lv_obj_set_style_text_color(lbl_title, COL_CYAN, 0);
    lv_obj_set_style_text_font(lbl_title, &lv_font_montserrat_12, 0);

    // Right container holding Digital Clock + Live Connection Diagnostics
    lv_obj_t *right_cont = lv_obj_create(header);
    lv_obj_set_size(right_cont, LV_SIZE_CONTENT, 22);
    lv_obj_set_style_bg_opa(right_cont, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(right_cont, 0, 0);
    lv_obj_set_style_pad_all(right_cont, 0, 0);
    lv_obj_set_flex_flow(right_cont, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(right_cont, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(right_cont, 10, 0);
    lv_obj_set_scrollable(right_cont, false);

    lbl_clock = lv_label_create(right_cont);
    lv_label_set_text(lbl_clock, "--:--:--");
    lv_obj_set_style_text_color(lbl_clock, COL_TEXT_LIGHT, 0);
    lv_obj_set_style_text_font(lbl_clock, &lv_font_montserrat_12, 0);

    lbl_conn_status = lv_label_create(right_cont);
    lv_label_set_text(lbl_conn_status, LV_SYMBOL_WIFI " WiFi: Init...");
    lv_obj_set_style_text_color(lbl_conn_status, COL_SKY_MUTED, 0);
    lv_obj_set_style_text_font(lbl_conn_status, &lv_font_montserrat_12, 0);

    // Divider Line
    lv_obj_t *line = lv_obj_create(card);
    lv_obj_set_size(line, 456, 1);
    lv_obj_set_style_bg_color(line, COL_CARD_BORDER, 0);
    lv_obj_set_style_bg_opa(line, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(line, 0, 0);
    lv_obj_set_style_pad_all(line, 0, 0);

    // 5 Log Rows
    lv_obj_t *list_cont = lv_obj_create(card);
    lv_obj_set_size(list_cont, 456, 104);
    lv_obj_set_style_bg_opa(list_cont, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(list_cont, 0, 0);
    lv_obj_set_style_pad_all(list_cont, 0, 0);
    lv_obj_set_flex_flow(list_cont, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(list_cont, LV_FLEX_ALIGN_SPACE_EVENLY, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_scrollable(list_cont, false);

    for (int i = 0; i < MAX_RECENT_ALERTS; i++) {
        lbl_alert_rows[i] = lv_label_create(list_cont);
        lv_obj_set_style_text_font(lbl_alert_rows[i], &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(lbl_alert_rows[i], COL_TEXT_LIGHT, 0);
        lv_label_set_long_mode(lbl_alert_rows[i], LV_LABEL_LONG_DOT);
        lv_obj_set_width(lbl_alert_rows[i], 456);

        if (i == 0) {
            lv_label_set_text(lbl_alert_rows[0], LV_SYMBOL_OK "  System Nominal - No Active Alerts");
            lv_obj_set_style_text_color(lbl_alert_rows[0], COL_AQUAMARINE, 0);
        } else {
            lv_label_set_text(lbl_alert_rows[i], "");
        }
    }
}

// -- Refresh Log Rows --------------------------------------------------
static void refresh_alert_rows(uint32_t now_ms)
{
    if (s_alert_count == 0) {
        lv_label_set_text(lbl_alert_rows[0], LV_SYMBOL_OK "  System Nominal - No Active Alerts");
        lv_obj_set_style_text_color(lbl_alert_rows[0], COL_AQUAMARINE, 0);
        for (int i = 1; i < MAX_RECENT_ALERTS; i++) {
            lv_label_set_text(lbl_alert_rows[i], "");
        }
        return;
    }

    for (int i = 0; i < MAX_RECENT_ALERTS; i++) {
        if (i < s_alert_count && s_recent_alerts[i].is_valid) {
            uint32_t elapsed_s = (now_ms >= s_recent_alerts[i].received_at_ms) ?
                                 ((now_ms - s_recent_alerts[i].received_at_ms) / 1000) : 0;
            char time_buf[16];
            if (elapsed_s < 5) {
                snprintf(time_buf, sizeof(time_buf), "Just now");
            } else if (elapsed_s < 60) {
                snprintf(time_buf, sizeof(time_buf), "%lus ago", (unsigned long)elapsed_s);
            } else {
                snprintf(time_buf, sizeof(time_buf), "%lum ago", (unsigned long)(elapsed_s / 60));
            }

            char buf[96];
            snprintf(buf, sizeof(buf), "• [%s] %s (%s)",
                     s_recent_alerts[i].node_id,
                     s_recent_alerts[i].msg,
                     time_buf);

            lv_label_set_text(lbl_alert_rows[i], buf);
            lv_obj_set_style_text_color(lbl_alert_rows[i],
                                        (i == 0) ? COL_CYAN : COL_TEXT_LIGHT, 0);
        } else {
            lv_label_set_text(lbl_alert_rows[i], "");
        }
    }
}

// -- Periodic 1Hz Callback ---------------------------------------------
static void ui_periodic_timer_cb(lv_timer_t *timer)
{
    LV_UNUSED(timer);
    ui_tick_1hz();
}

void ui_tick_1hz(void)
{
    uint32_t now_ms = lv_tick_get();

    // 1. Update 90-second temperature chart
    if (chart_temp && ser_temp) {
        if (s_has_received_packet) {
            int32_t y_val = (int32_t)(s_latest_temp + 0.5f);
            lv_chart_set_next_value(chart_temp, ser_temp, y_val);
        }
    }

    // 2. Update digital clock (NTP synced local time or uptime fallback)
    if (lbl_clock) {
        time_t now = time(NULL);
        struct tm timeinfo;
        localtime_r(&now, &timeinfo);
        char clock_buf[16];
        if (timeinfo.tm_year >= (2020 - 1900)) {
            snprintf(clock_buf, sizeof(clock_buf), "%02d:%02d:%02d",
                     timeinfo.tm_hour, timeinfo.tm_min, timeinfo.tm_sec);
        } else {
            uint32_t up_s = now_ms / 1000;
            snprintf(clock_buf, sizeof(clock_buf), "%02lu:%02lu",
                     (unsigned long)(up_s / 60), (unsigned long)(up_s % 60));
        }
        lv_label_set_text(lbl_clock, clock_buf);
    }

    // 3. Update connection status label (Option 2: constant clean "MQTT: Online")
    if (lbl_conn_status) {
        CommConnectionState state = mqtt_receiver_get_connection_state();
        const char *diag = mqtt_receiver_get_diagnostic_str();
        char conn_buf[64];

        if (state == CONN_STATE_MQTT_CONNECTED) {
            snprintf(conn_buf, sizeof(conn_buf), LV_SYMBOL_WIFI " MQTT: Online");
            lv_obj_set_style_text_color(lbl_conn_status, COL_AQUAMARINE, 0);
        } else if (state == CONN_STATE_WIFI_CONNECTING || state == CONN_STATE_MQTT_CONNECTING || state == CONN_STATE_WIFI_CONNECTED) {
            snprintf(conn_buf, sizeof(conn_buf), LV_SYMBOL_WIFI " %s", diag);
            lv_obj_set_style_text_color(lbl_conn_status, COL_SKY_MUTED, 0);
        } else {
            snprintf(conn_buf, sizeof(conn_buf), LV_SYMBOL_WARNING " %s", diag);
            lv_obj_set_style_text_color(lbl_conn_status, COL_ALERT_WARN, 0);
        }
        lv_label_set_text(lbl_conn_status, conn_buf);
    }

    // 3. Refresh elapsed time on alert log rows
    refresh_alert_rows(now_ms);
}

// -- Public API --------------------------------------------------------
void ui_init(void)
{
    styles_init();

    lv_obj_t *scr = lv_screen_active();
    lv_obj_set_style_bg_color(scr, COL_SCREEN_BG, 0);
    lv_obj_set_style_bg_opa(scr, LV_OPA_COVER, 0);
    lv_obj_set_flex_flow(scr, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(scr, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_all(scr, 4, 0);
    lv_obj_set_style_pad_row(scr, 4, 0);
    lv_obj_set_scrollable(scr, false);

    // Top Row Container (Height: 154px, Width: 472px)
    lv_obj_t *top_row = lv_obj_create(scr);
    lv_obj_set_size(top_row, 472, 154);
    lv_obj_set_style_bg_opa(top_row, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(top_row, 0, 0);
    lv_obj_set_style_pad_all(top_row, 0, 0);
    lv_obj_set_flex_flow(top_row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(top_row, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_scrollable(top_row, false);

    // 3 Upper Widgets: 3/5 (Temp), 1/5 (Humidity), 1/5 (CO2)
    build_temp_card(top_row);
    build_humidity_card(top_row);
    build_co2_card(top_row);

    // Bottom Widget (1/2 Height: 154px, Full Width: 472px)
    build_alert_card(scr);

    // Create 1Hz LVGL periodic timer
    lv_timer_create(ui_periodic_timer_cb, 1000, NULL);
}

void ui_add_alert(const char *node_id, uint8_t alert_code, const char *msg)
{
    if (msg == NULL || msg[0] == '\0') {
        return;
    }

    // Shift existing alerts down by 1 position
    for (int i = MAX_RECENT_ALERTS - 1; i > 0; i--) {
        s_recent_alerts[i] = s_recent_alerts[i - 1];
    }

    // Insert new alert at index 0 (newest on top)
    if (node_id) {
        strncpy(s_recent_alerts[0].node_id, node_id, MAX_NODE_ID_LEN - 1);
        s_recent_alerts[0].node_id[MAX_NODE_ID_LEN - 1] = '\0';
    } else {
        strncpy(s_recent_alerts[0].node_id, "unknown", MAX_NODE_ID_LEN - 1);
    }
    s_recent_alerts[0].alert_code = alert_code;
    strncpy(s_recent_alerts[0].msg, msg, MAX_ALERT_MSG_LEN - 1);
    s_recent_alerts[0].msg[MAX_ALERT_MSG_LEN - 1] = '\0';
    s_recent_alerts[0].received_at_ms = lv_tick_get();
    s_recent_alerts[0].is_valid = true;

    if (s_alert_count < MAX_RECENT_ALERTS) {
        s_alert_count++;
    }

    refresh_alert_rows(lv_tick_get());
}

void ui_update_telemetry(const SmartGardenPacket *pkt)
{
    if (pkt == NULL) {
        return;
    }

    s_has_received_packet = true;
    s_last_packet_millis = lv_tick_get();
    s_latest_temp = pkt->temperature;
    s_latest_hum = pkt->humidity;
    s_latest_co2 = pkt->co2_ppm;

    // Update Temperature Label
    if (lbl_temp_val) {
        char buf[24];
        snprintf(buf, sizeof(buf), "%.1f °C", pkt->temperature);
        lv_label_set_text(lbl_temp_val, buf);
    }

    // Update Humidity Arc & Label
    if (arc_humidity && lbl_hum_val) {
        int hum_val = (int)(pkt->humidity + 0.5f);
        if (hum_val < 0) hum_val = 0;
        if (hum_val > 100) hum_val = 100;
        lv_arc_set_value(arc_humidity, hum_val);

        char buf[16];
        snprintf(buf, sizeof(buf), "%d%%", hum_val);
        lv_label_set_text(lbl_hum_val, buf);
        lv_obj_center(lbl_hum_val);
    }

    // Update CO2 Arc & Label (Unit: ppm)
    if (arc_co2 && lbl_co2_val) {
        int co2_gauge_val = (int)pkt->co2_ppm;
        if (co2_gauge_val < CO2_MIN_PPM) co2_gauge_val = CO2_MIN_PPM;
        if (co2_gauge_val > CO2_MAX_PPM) co2_gauge_val = CO2_MAX_PPM;
        lv_arc_set_value(arc_co2, co2_gauge_val);

        char buf[20];
        snprintf(buf, sizeof(buf), "%u\nppm", pkt->co2_ppm);
        lv_label_set_text(lbl_co2_val, buf);
        lv_obj_center(lbl_co2_val);
    }

    // Push new alert if alert_code indicates an alert condition
    if (pkt->alert_code > 0 && pkt->alert_msg[0] != '\0') {
        ui_add_alert(pkt->node_id, pkt->alert_code, pkt->alert_msg);
    }
}
