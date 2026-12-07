import {
  ArrowSquareOut,
  Cpu,
  GitBranch,
  GraduationCap,
  Users,
} from "@phosphor-icons/react";
import { HcmutLogoLink } from "../components/ui/HcmutLogoLink";
import { usePrefs } from "../context/PrefsContext";

interface TeamMember {
  name: string;
  studentId: string;
  website?: string;
}

const TEAM_MEMBERS: ReadonlyArray<TeamMember> = [
  {
    name: "Duong Khoi Nguyen",
    studentId: "2312333",
    website: "https://github.com/dkh01nguyen",
  },
  {
    name: "Nguyen Thai Hoang",
    studentId: "2311062",
    website: "https://github.com/ju44n-9999",
  },
  {
    name: "Cao Quang Don",
    studentId: "2310752",
    website: "https://github.com/CQDdon",
  },
  {
    name: "Nguyen Hung Thinh",
    studentId: "2313287",
    website: "https://hungthinhcloud.freeddns.org",
  },
];

const REPOSITORY_URL = "https://github.com/dkh01nguyen/htn-hk261.git";
const REPOSITORY_WEB_URL = "https://github.com/dkh01nguyen/htn-hk261";

/**
 * Project metadata and academic attribution page (`/about`).
 */
export function AboutPage() {
  const { prefs, t } = usePrefs();
  const isVi = prefs.language === "vi";

  return (
    <div style={{ display: "grid", gap: "1.25rem", maxInlineSize: "960px" }}>
      <header
        className="glass-card"
        style={{
          display: "flex",
          flexWrap: "wrap",
          alignItems: "center",
          justifyContent: "space-between",
          gap: "1rem",
        }}
      >
        <div style={{ display: "grid", gap: "0.3rem" }}>
          <div style={{ display: "flex", alignItems: "center", gap: "0.6rem" }}>
            <h1 style={{ margin: 0, fontSize: "1.75rem", letterSpacing: "-0.02em" }}>
              {t("about.title")}
            </h1>
            <span className="badge badge--ok tabular">CO3053 · 261</span>
          </div>
          <p style={{ margin: 0, color: "var(--text-secondary)" }}>
            {t("about.subtitle")} — miotGarden (HCMUT Academic IoT Project)
          </p>
        </div>

        <HcmutLogoLink />
      </header>

      {/* Course, Copyright, License & Repository Metadata */}
      <section
        className="glass-card"
        style={{ display: "grid", gap: "1rem" }}
      >
        <h2
          style={{
            margin: 0,
            fontSize: "1.1rem",
            display: "flex",
            alignItems: "center",
            gap: "0.5rem",
          }}
        >
          <GraduationCap size={20} aria-hidden="true" />
          <span>{isVi ? "Thông tin học thuật & Bản quyền" : "Project Metadata"}</span>
        </h2>

        <dl
          style={{
            margin: 0,
            display: "grid",
            gridTemplateColumns: "repeat(auto-fit, minmax(220px, 1fr))",
            gap: "0.9rem",
          }}
        >
          <div>
            <dt style={{ fontSize: "0.78rem", color: "var(--text-muted)" }}>
              {t("about.institution")}
            </dt>
            <dd style={{ margin: "0.2rem 0 0", fontWeight: 600 }}>
              {t("about.institutionValue")}
            </dd>
          </div>

          <div>
            <dt style={{ fontSize: "0.78rem", color: "var(--text-muted)" }}>
              {t("about.course")}
            </dt>
            <dd className="tabular" style={{ margin: "0.2rem 0 0", fontWeight: 600 }}>
              CO3053 — Semester 261
            </dd>
          </div>

          <div>
            <dt style={{ fontSize: "0.78rem", color: "var(--text-muted)" }}>
              {isVi ? "Giảng viên hướng dẫn" : "Professor"}
            </dt>
            <dd style={{ margin: "0.2rem 0 0", fontWeight: 600 }}>
              Mr. Nguyen Hoa Hung
            </dd>
          </div>

          <div>
            <dt style={{ fontSize: "0.78rem", color: "var(--text-muted)" }}>
              {t("about.copyright")}
            </dt>
            <dd className="tabular" style={{ margin: "0.2rem 0 0", fontWeight: 600 }}>
              2026 © HCMUT-CO3053-261-18
            </dd>
          </div>

          <div>
            <dt style={{ fontSize: "0.78rem", color: "var(--text-muted)" }}>
              {t("about.license")}
            </dt>
            <dd style={{ margin: "0.2rem 0 0", fontWeight: 600 }}>MIT License</dd>
          </div>

          <div>
            <dt style={{ fontSize: "0.78rem", color: "var(--text-muted)" }}>
              {isVi ? "Kho mã nguồn" : "Repository"}
            </dt>
            <dd style={{ margin: "0.2rem 0 0", fontWeight: 600 }}>
              <a
                href={REPOSITORY_WEB_URL}
                target="_blank"
                rel="noopener noreferrer"
                className="tabular"
                style={{
                  display: "inline-flex",
                  alignItems: "center",
                  gap: "0.35rem",
                  wordBreak: "break-all",
                }}
              >
                <GitBranch size={15} aria-hidden="true" />
                <span>{REPOSITORY_URL}</span>
                <ArrowSquareOut size={14} aria-hidden="true" />
              </a>
            </dd>
          </div>
        </dl>
      </section>

      {/* Team Members */}
      <section className="glass-card" style={{ display: "grid", gap: "1rem" }}>
        <h2
          style={{
            margin: 0,
            fontSize: "1.1rem",
            display: "flex",
            alignItems: "center",
            gap: "0.5rem",
          }}
        >
          <Users size={20} aria-hidden="true" />
          <span>{isVi ? "Thành viên nhóm" : "Team Members"}</span>
        </h2>

        <ul
          style={{
            listStyle: "none",
            margin: 0,
            padding: 0,
            display: "grid",
            gridTemplateColumns: "repeat(auto-fit, minmax(220px, 1fr))",
            gap: "0.85rem",
          }}
        >
          {TEAM_MEMBERS.map((member) => (
            <li
              key={member.studentId}
              style={{
                padding: "0.9rem 1rem",
                borderRadius: "var(--radius-md)",
                border: "1px solid var(--border-glass)",
                background: "var(--surface-subtle)",
                display: "grid",
                gap: "0.35rem",
              }}
            >
              <div style={{ fontWeight: 700, fontSize: "0.98rem" }}>{member.name}</div>
              <div
                className="tabular"
                style={{ fontSize: "0.85rem", color: "var(--text-secondary)" }}
              >
                {isVi ? "MSSV:" : "Student ID:"} {member.studentId}
              </div>
              {member.website ? (
                <a
                  href={member.website}
                  target="_blank"
                  rel="noopener noreferrer"
                  style={{
                    fontSize: "0.82rem",
                    display: "inline-flex",
                    alignItems: "center",
                    gap: "0.3rem",
                    wordBreak: "break-all",
                  }}
                >
                  <span>{member.website}</span>
                  <ArrowSquareOut size={13} aria-hidden="true" />
                </a>
              ) : null}
            </li>
          ))}
        </ul>
      </section>

      {/* System Architecture */}
      <section className="glass-card" style={{ display: "grid", gap: "0.75rem" }}>
        <h2
          style={{
            margin: 0,
            fontSize: "1.1rem",
            display: "flex",
            alignItems: "center",
            gap: "0.5rem",
          }}
        >
          <Cpu size={20} aria-hidden="true" />
          <span>{t("about.architectureTitle")}</span>
        </h2>
        <p style={{ margin: 0, color: "var(--text-secondary)", lineHeight: 1.65 }}>
          {t("about.architectureDesc")}
        </p>
        <div
          style={{
            display: "flex",
            flexWrap: "wrap",
            gap: "0.5rem",
            paddingTop: "0.25rem",
          }}
        >
          <span className="badge badge--neutral">ESP32-S3</span>
          <span className="badge badge--neutral">ES-CO2-01 CO₂</span>
          <span className="badge badge--neutral">RT-WS-N01-PE (SHT40)</span>
          <span className="badge badge--neutral">MQTT + LWT</span>
          <span className="badge badge--neutral">Python Collector</span>
          <span className="badge badge--neutral">SQLite WAL</span>
          <span className="badge badge--ok">FastAPI Read-Only</span>
          <span className="badge badge--ok">React + ECharts</span>
        </div>
      </section>
    </div>
  );
}
