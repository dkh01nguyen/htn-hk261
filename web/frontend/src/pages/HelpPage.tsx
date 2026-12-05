import { Link } from "react-router-dom";
import {
  ArrowSquareOut,
  BookOpen,
  Cpu,
  DownloadSimple,
  GitBranch,
  Layout,
  Question,
  Wrench,
} from "@phosphor-icons/react";
import { usePrefs } from "../context/PrefsContext";

const REPO_URL = "https://github.com/dkh01nguyen/htn-hk261";
const ISSUES_URL = "https://github.com/dkh01nguyen/htn-hk261/issues";

/**
 * User guide, FAQs, telemetry legend, and troubleshooting page (`/help`).
 */
export function HelpPage() {
  const { prefs, t } = usePrefs();
  const isVi = prefs.language === "vi";

  return (
    <div style={{ display: "grid", gap: "1.25rem", maxInlineSize: "960px" }}>
      <header>
        <h1 style={{ margin: 0, fontSize: "1.75rem", letterSpacing: "-0.02em" }}>
          {t("help.title")}
        </h1>
        <p style={{ margin: "0.25rem 0 0", color: "var(--text-secondary)" }}>
          {t("help.subtitle")}
        </p>
      </header>

      {/* Quick Start Cards: Widgets, Export, Hardware */}
      <div
        style={{
          display: "grid",
          gridTemplateColumns: "repeat(auto-fit, minmax(260px, 1fr))",
          gap: "1rem",
        }}
      >
        <section className="glass-card" style={{ display: "grid", gap: "0.6rem" }}>
          <h2
            style={{
              margin: 0,
              fontSize: "1.05rem",
              display: "flex",
              alignItems: "center",
              gap: "0.45rem",
            }}
          >
            <Layout size={18} aria-hidden="true" />
            <span>
              {isVi ? "Tiện ích & localStorage" : "Dashboard Widgets & localStorage"}
            </span>
          </h2>
          <p style={{ margin: 0, fontSize: "0.9rem", color: "var(--text-secondary)" }}>
            {isVi
              ? "Bố cục bảng điều khiển (/home) có thể kéo thả và thay đổi kích thước, được lưu cục bộ trong khóa miotgarden_widgets_v1. Giao diện, ngôn ngữ và ngưỡng cảnh báo được lưu trong miotgarden_prefs_v1."
              : "The /home dashboard supports drag-and-drop widget layouts saved locally under miotgarden_widgets_v1. Theme, language, polling rate, and local thresholds persist in miotgarden_prefs_v1."}
          </p>
          <div>
            <Link to="/settings" className="btn btn--sm">
              {t("nav.settings")}
            </Link>
          </div>
        </section>

        <section className="glass-card" style={{ display: "grid", gap: "0.6rem" }}>
          <h2
            style={{
              margin: 0,
              fontSize: "1.05rem",
              display: "flex",
              alignItems: "center",
              gap: "0.45rem",
            }}
          >
            <DownloadSimple size={18} aria-hidden="true" />
            <span>
              {isVi ? "Lọc trạm & Xuất CSV/JSON" : "Station Filtering & Export"}
            </span>
          </h2>
          <p style={{ margin: 0, fontSize: "0.9rem", color: "var(--text-secondary)" }}>
            {isVi
              ? "Tại /station, lọc theo mã trạm, địa chỉ IP, firmware hoặc trạng thái (Trực tuyến, Ngoại tuyến, Có cảnh báo). Xuất dữ liệu nguyên bản theo khung giờ 1h đến All dưới dạng CSV hoặc JSON."
              : "On /station, filter by node ID, IP, firmware, or status pills (All, Online, Offline, Alerts). Export immutable telemetry across 1h to All ranges in CSV or JSON format, optionally including MQTT status events."}
          </p>
          <div>
            <Link to="/station" className="btn btn--sm">
              {t("nav.stations")}
            </Link>
          </div>
        </section>

        <section className="glass-card" style={{ display: "grid", gap: "0.6rem" }}>
          <h2
            style={{
              margin: 0,
              fontSize: "1.05rem",
              display: "flex",
              alignItems: "center",
              gap: "0.45rem",
            }}
          >
            <Cpu size={18} aria-hidden="true" />
            <span>
              {isVi ? "Chỉ báo phần cứng & Trạng thái" : "Telemetry & Status Indicators"}
            </span>
          </h2>
          <p style={{ margin: 0, fontSize: "0.9rem", color: "var(--text-secondary)" }}>
            {isVi
              ? "Mỗi nút ESP32-S3 gửi dữ liệu từ cảm biến ES-CO2-01 (CO2) và RT-WS-N01-PE (SHT40 Nhiệt độ/Độ ẩm) qua RS485 Modbus kèm cờ valid_co2, valid_th, anomaly, RSSI và thời gian hoạt động (uptime)."
              : "Each ESP32-S3 node reports ES-CO2-01 (CO₂) and RT-WS-N01-PE (SHT40 Temp/RH) readings over RS485 Modbus alongside valid_co2, valid_th, anomaly flags, Wi-Fi RSSI (dBm), and uptime."}
          </p>
          <div style={{ display: "flex", flexWrap: "wrap", gap: "0.35rem" }}>
            <span className="badge badge--ok">{t("common.online")}</span>
            <span className="badge badge--warn">{t("common.alert")}</span>
            <span className="badge badge--danger">{t("common.offline")}</span>
            <span className="badge badge--neutral">{t("common.retained")}</span>
          </div>
        </section>
      </div>

      {/* FAQs Accordion (semantic <details>/<summary>, no headings inside <summary>) */}
      <section
        className="glass-card"
        aria-labelledby="help-faq-heading"
        style={{ display: "grid", gap: "0.75rem" }}
      >
        <h2
          id="help-faq-heading"
          style={{
            margin: 0,
            fontSize: "1.15rem",
            display: "flex",
            alignItems: "center",
            gap: "0.5rem",
          }}
        >
          <Question size={20} aria-hidden="true" />
          <span>{t("help.faqTitle")}</span>
        </h2>

        <details
          open
          style={{
            padding: "0.75rem 0.95rem",
            borderRadius: "var(--radius-md)",
            border: "1px solid var(--border-glass)",
            background: "var(--surface-subtle)",
          }}
        >
          <summary style={{ fontWeight: 700, cursor: "pointer" }}>
            {t("help.readOnlyQ")}
          </summary>
          <p
            style={{
              margin: "0.6rem 0 0",
              color: "var(--text-secondary)",
              fontSize: "0.92rem",
            }}
          >
            {t("help.readOnlyA")}
          </p>
        </details>

        <details
          style={{
            padding: "0.75rem 0.95rem",
            borderRadius: "var(--radius-md)",
            border: "1px solid var(--border-glass)",
            background: "var(--surface-subtle)",
          }}
        >
          <summary style={{ fontWeight: 700, cursor: "pointer" }}>
            {t("help.exportQ")}
          </summary>
          <p
            style={{
              margin: "0.6rem 0 0",
              color: "var(--text-secondary)",
              fontSize: "0.92rem",
            }}
          >
            {t("help.exportA")}
          </p>
        </details>

        <details
          style={{
            padding: "0.75rem 0.95rem",
            borderRadius: "var(--radius-md)",
            border: "1px solid var(--border-glass)",
            background: "var(--surface-subtle)",
          }}
        >
          <summary style={{ fontWeight: 700, cursor: "pointer" }}>
            {t("help.thresholdQ")}
          </summary>
          <p
            style={{
              margin: "0.6rem 0 0",
              color: "var(--text-secondary)",
              fontSize: "0.92rem",
            }}
          >
            {t("help.thresholdA")}
          </p>
        </details>
      </section>

      {/* Troubleshooting */}
      <section className="glass-card" style={{ display: "grid", gap: "0.85rem" }}>
        <h2
          style={{
            margin: 0,
            fontSize: "1.15rem",
            display: "flex",
            alignItems: "center",
            gap: "0.5rem",
          }}
        >
          <Wrench size={20} aria-hidden="true" />
          <span>{isVi ? "Khắc phục sự cố" : "Troubleshooting"}</span>
        </h2>

        <div style={{ display: "grid", gap: "0.75rem" }}>
          <div
            style={{
              padding: "0.85rem 1rem",
              borderRadius: "var(--radius-md)",
              border: "1px solid var(--border-glass)",
              background: "var(--surface-subtle)",
            }}
          >
            <div style={{ fontWeight: 700, marginBottom: "0.25rem" }}>
              {isVi
                ? "Trạm hiển thị Ngoại tuyến (Offline LWT)"
                : "Station shows Offline (MQTT LWT)"}
            </div>
            <p style={{ margin: 0, fontSize: "0.9rem", color: "var(--text-secondary)" }}>
              {isVi
                ? "MQTT broker phát hành bản tin Last Will & Testament (retained) với online = false khi ESP32-S3 mất kết nối Wi-Fi hoặc nguồn. Kiểm tra nguồn cấp, cường độ RSSI lần cuối và nhật ký trạng thái trên trang chi tiết trạm."
                : "The MQTT broker publishes a retained Last Will & Testament (LWT) status event with online = false when an ESP32-S3 loses Wi-Fi or power. Check node power, last RSSI reading, and the Connectivity & Status History table on the station detail page."}
            </p>
          </div>

          <div
            style={{
              padding: "0.85rem 1rem",
              borderRadius: "var(--radius-md)",
              border: "1px solid var(--border-glass)",
              background: "var(--surface-subtle)",
            }}
          >
            <div style={{ fontWeight: 700, marginBottom: "0.25rem" }}>
              {isVi
                ? "Giá trị đo hiển thị — (null) hoặc nhãn Lỗi (Invalid)"
                : "Readings show — (null) or Invalid badge"}
            </div>
            <p style={{ margin: 0, fontSize: "0.9rem", color: "var(--text-secondary)" }}>
              {isVi
                ? "Khi ES-CO2-01 hoặc RT-WS-N01-PE (SHT40) chưa sẵn sàng khởi động hoặc lỗi giao tiếp RS485/Modbus, firmware đặt valid_co2 = false hoặc valid_th = false và gửi giá trị null. Các mẫu không hợp lệ được lọc khỏi biểu đồ."
                : "When ES-CO2-01 or RT-WS-N01-PE (SHT40) is warming up or encounters an RS485/Modbus read error, firmware sets valid_co2 = false or valid_th = false with null values. Invalid points are omitted from trend charts."}
            </p>
          </div>

          <div
            style={{
              padding: "0.85rem 1rem",
              borderRadius: "var(--radius-md)",
              border: "1px solid var(--border-glass)",
              background: "var(--surface-subtle)",
            }}
          >
            <div style={{ fontWeight: 700, marginBottom: "0.25rem" }}>
              {isVi
                ? "Dữ liệu Modbus / cảm biến bị cũ (Stale)"
                : "Stale Modbus / sensor polling"}
            </div>
            <p style={{ margin: 0, fontSize: "0.9rem", color: "var(--text-secondary)" }}>
              {isVi
                ? "Nếu dấu thời gian Lần cuối (Last Seen) và số thứ tự seq không tăng dù trạm vẫn trực tuyến, hãy kiểm tra bộ thu Python collector, đường truyền bus cảm biến/Modbus và tiến trình đồng bộ SQLite WAL."
                : "If the Last Seen timestamp and seq counter stop advancing while the node remains online, inspect the Python MQTT collector service, sensor/Modbus bus wiring, and SQLite WAL checkpointing."}
            </p>
          </div>
        </div>
      </section>

      {/* Repository & Support Links */}
      <section
        className="glass-card"
        style={{
          display: "flex",
          flexWrap: "wrap",
          alignItems: "center",
          justifyContent: "space-between",
          gap: "0.85rem",
        }}
      >
        <div style={{ display: "flex", alignItems: "center", gap: "0.6rem" }}>
          <BookOpen size={20} aria-hidden="true" />
          <div>
            <div style={{ fontWeight: 700 }}>
              {isVi ? "Mã nguồn & Báo lỗi" : "Source Code & Issue Tracker"}
            </div>
            <div style={{ fontSize: "0.85rem", color: "var(--text-secondary)" }}>
              {isVi
                ? "Xem tài liệu dự án hoặc báo cáo sự cố trên GitHub."
                : "Browse repository documentation or report bugs on GitHub."}
            </div>
          </div>
        </div>

        <div style={{ display: "flex", flexWrap: "wrap", gap: "0.6rem" }}>
          <a
            href={REPO_URL}
            target="_blank"
            rel="noopener noreferrer"
            className="btn btn--sm"
          >
            <GitBranch size={15} aria-hidden="true" />
            <span>{t("footer.github")}</span>
            <ArrowSquareOut size={13} aria-hidden="true" />
          </a>
          <a
            href={ISSUES_URL}
            target="_blank"
            rel="noopener noreferrer"
            className="btn btn--sm btn--primary"
          >
            <span>{isVi ? "Báo cáo sự cố" : "Report an Issue"}</span>
            <ArrowSquareOut size={13} aria-hidden="true" />
          </a>
        </div>
      </section>
    </div>
  );
}
