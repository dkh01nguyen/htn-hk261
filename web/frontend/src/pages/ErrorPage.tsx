import { Link, useSearchParams } from "react-router-dom";
import { Broadcast, House, Leaf, WarningOctagon } from "@phosphor-icons/react";
import { usePrefs } from "../context/PrefsContext";

export type ErrorCode = "404" | "500" | "503";

export interface ErrorPageProps {
  defaultCode?: ErrorCode;
}

function normalizeCode(raw: string | null, fallback: ErrorCode): ErrorCode {
  if (raw === "404" || raw === "500" || raw === "503") {
    return raw;
  }
  return fallback;
}

/**
 * Friendly error / 404 Zen glass card (`/errors` and wildcard `*`).
 * Accepts `defaultCode` prop and overrides from `?code=` query parameter.
 */
export function ErrorPage({ defaultCode = "404" }: ErrorPageProps) {
  const [searchParams] = useSearchParams();
  const { prefs, t } = usePrefs();
  const isVi = prefs.language === "vi";

  const code = normalizeCode(searchParams.get("code"), defaultCode);

  const copy = (() => {
    if (code === "500") {
      return {
        title: isVi ? "Lỗi hệ thống nội bộ" : "Internal server error",
        desc: isVi
          ? "Đã xảy ra sự cố không mong muốn khi truy vấn dữ liệu đo lường."
          : "An unexpected error occurred while reading telemetry data.",
      };
    }
    if (code === "503") {
      return {
        title: isVi ? "Dịch vụ tạm thời gián đoạn" : "Service temporarily unavailable",
        desc: isVi
          ? "Máy chủ API hoặc cơ sở dữ liệu SQLite đang bận. Vui lòng thử lại sau."
          : "The API service or SQLite telemetry store is temporarily unavailable. Please try again shortly.",
      };
    }
    return {
      title: t("errors.notFoundTitle"),
      desc: t("errors.notFoundDesc"),
    };
  })();

  return (
    <section
      className="glass-card"
      style={{
        maxInlineSize: "640px",
        marginInline: "auto",
        marginBlock: "2rem",
        padding: "clamp(1.5rem, 4vw, 2.5rem)",
        display: "grid",
        gap: "1rem",
        textAlign: "center",
        justifyItems: "center",
      }}
    >
      <div
        style={{
          display: "inline-flex",
          alignItems: "center",
          justifyContent: "center",
          inlineSize: "52px",
          blockSize: "52px",
          borderRadius: "var(--radius-pill)",
          background: "var(--accent-soft)",
          border: "1px solid var(--border-glass)",
          color: "var(--accent)",
        }}
      >
        <WarningOctagon size={26} weight="bold" aria-hidden="true" />
      </div>

      <div
        className="tabular"
        style={{
          fontSize: "3rem",
          fontWeight: 800,
          lineHeight: 1,
          letterSpacing: "-0.04em",
          color: "var(--accent)",
        }}
      >
        {code}
      </div>

      <h1 style={{ margin: 0, fontSize: "1.55rem", letterSpacing: "-0.02em" }}>
        {copy.title}
      </h1>

      <p style={{ margin: 0, color: "var(--text-secondary)", maxInlineSize: "48ch" }}>
        {copy.desc}
      </p>

      <div
        style={{
          display: "flex",
          flexWrap: "wrap",
          justifyContent: "center",
          gap: "0.65rem",
          paddingTop: "0.5rem",
        }}
      >
        <Link to="/home" className="btn btn--primary">
          <House size={16} weight="bold" aria-hidden="true" />
          <span>{t("errors.backHome")}</span>
        </Link>
        <Link to="/station" className="btn">
          <Broadcast size={16} weight="bold" aria-hidden="true" />
          <span>{t("nav.stations")}</span>
        </Link>
        <Link to="/" className="btn">
          <Leaf size={16} weight="bold" aria-hidden="true" />
          <span>{t("errors.backLanding")}</span>
        </Link>
      </div>
    </section>
  );
}
