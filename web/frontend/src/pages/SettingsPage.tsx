import { useEffect, useId, useState } from "react";
import {
  ArrowCounterClockwise,
  BellSlash,
  ChartLine,
  Layout,
  Palette,
  Sliders,
} from "@phosphor-icons/react";
import type { Language } from "../i18n";
import {
  usePrefs,
  type ThemePreference,
  type ThresholdPrefs,
} from "../context/PrefsContext";
import { useToast } from "../context/ToastContext";

const WIDGETS_STORAGE_KEY = "miotgarden_widgets_v1";

const REFRESH_OPTIONS: ReadonlyArray<number> = [0, 5000, 10000, 30000, 60000];

type ThresholdKey = keyof ThresholdPrefs;

type ThresholdDraft = Record<ThresholdKey, string>;

function toDraft(thresholds: ThresholdPrefs): ThresholdDraft {
  return {
    co2Warn: String(thresholds.co2Warn),
    co2Crit: String(thresholds.co2Crit),
    tempMin: String(thresholds.tempMin),
    tempMax: String(thresholds.tempMax),
    rhMin: String(thresholds.rhMin),
    rhMax: String(thresholds.rhMax),
  };
}

/**
 * Browser-local preferences page (`/settings`).
 * Persists theme, language, polling/chart options, and alert thresholds in localStorage.
 */
export function SettingsPage() {
  const { prefs, setTheme, setLanguage, updatePrefs, updateThresholds, resetPrefs, t } =
    usePrefs();
  const { showToast } = useToast();
  const isVi = prefs.language === "vi";

  const themeId = useId();
  const langId = useId();
  const refreshId = useId();
  const smoothId = useId();
  const animateId = useId();
  const silentId = useId();
  const co2WarnId = useId();
  const co2CritId = useId();
  const tempMinId = useId();
  const tempMaxId = useId();
  const rhMinId = useId();
  const rhMaxId = useId();

  const [draft, setDraft] = useState<ThresholdDraft>(() => toDraft(prefs.thresholds));

  useEffect(() => {
    setDraft(toDraft(prefs.thresholds));
  }, [prefs.thresholds]);

  const handleThresholdChange = (key: ThresholdKey, rawValue: string) => {
    setDraft((prev) => ({ ...prev, [key]: rawValue }));
    if (rawValue.trim() === "") return;
    const parsed = Number(rawValue);
    if (Number.isFinite(parsed)) {
      updateThresholds({ [key]: parsed });
    }
  };

  const handleThresholdBlur = (key: ThresholdKey) => {
    const parsed = Number(draft[key]);
    if (draft[key].trim() === "" || !Number.isFinite(parsed)) {
      setDraft((prev) => ({ ...prev, [key]: String(prefs.thresholds[key]) }));
    }
  };

  const handleResetPrefs = () => {
    resetPrefs();
    showToast({ message: t("settings.resetToast"), variant: "success" });
  };

  const handleResetWidgets = () => {
    try {
      window.localStorage.removeItem(WIDGETS_STORAGE_KEY);
    } catch {
      // ignore storage access issues
    }
    showToast({
      message: isVi
        ? "Đã đặt lại bố cục tiện ích bảng điều khiển"
        : "Dashboard widget layout reset to defaults",
      variant: "success",
    });
  };

  const co2OrderInvalid = prefs.thresholds.co2Crit <= prefs.thresholds.co2Warn;
  const tempOrderInvalid = prefs.thresholds.tempMax <= prefs.thresholds.tempMin;
  const rhOrderInvalid = prefs.thresholds.rhMax <= prefs.thresholds.rhMin;

  return (
    <div style={{ display: "grid", gap: "1.25rem", maxInlineSize: "880px" }}>
      <header>
        <h1 style={{ margin: 0, fontSize: "1.75rem", letterSpacing: "-0.02em" }}>
          {t("settings.title")}
        </h1>
        <p style={{ margin: "0.25rem 0 0", color: "var(--text-secondary)" }}>
          {t("settings.subtitle")}
        </p>
      </header>

      {/* Appearance & Language */}
      <section className="glass-card">
        <fieldset style={{ border: 0, margin: 0, padding: 0, display: "grid", gap: "1rem" }}>
          <legend
            style={{
              display: "flex",
              alignItems: "center",
              gap: "0.5rem",
              fontSize: "1.05rem",
              fontWeight: 700,
              marginBottom: "0.25rem",
            }}
          >
            <Palette size={18} aria-hidden="true" />
            <span>{t("settings.appearance")}</span>
          </legend>

          <div
            style={{
              display: "grid",
              gridTemplateColumns: "repeat(auto-fit, minmax(220px, 1fr))",
              gap: "1rem",
            }}
          >
            <div style={{ display: "grid", gap: "0.35rem" }}>
              <label htmlFor={themeId} style={{ fontSize: "0.875rem", fontWeight: 600 }}>
                {t("settings.themeLabel")}
              </label>
              <select
                id={themeId}
                name="theme"
                className="select"
                value={prefs.theme}
                onChange={(event) => setTheme(event.target.value as ThemePreference)}
              >
                <option value="dark">{t("settings.themes.dark")}</option>
                <option value="light">{t("settings.themes.light")}</option>
                <option value="auto">{t("settings.themes.auto")}</option>
              </select>
            </div>

            <div style={{ display: "grid", gap: "0.35rem" }}>
              <label htmlFor={langId} style={{ fontSize: "0.875rem", fontWeight: 600 }}>
                {t("settings.languageLabel")}
              </label>
              <select
                id={langId}
                name="language"
                className="select"
                value={prefs.language}
                onChange={(event) => setLanguage(event.target.value as Language)}
              >
                <option value="en">{t("settings.languages.en")}</option>
                <option value="vi">{t("settings.languages.vi")}</option>
              </select>
            </div>
          </div>
        </fieldset>
      </section>

      {/* Polling & Charts */}
      <section className="glass-card">
        <fieldset style={{ border: 0, margin: 0, padding: 0, display: "grid", gap: "1rem" }}>
          <legend
            style={{
              display: "flex",
              alignItems: "center",
              gap: "0.5rem",
              fontSize: "1.05rem",
              fontWeight: 700,
              marginBottom: "0.25rem",
            }}
          >
            <ChartLine size={18} aria-hidden="true" />
            <span>{t("settings.telemetrySection")}</span>
          </legend>

          <div style={{ display: "grid", gap: "0.35rem", maxInlineSize: "320px" }}>
            <label htmlFor={refreshId} style={{ fontSize: "0.875rem", fontWeight: 600 }}>
              {t("settings.refreshLabel")}
            </label>
            <select
              id={refreshId}
              name="refreshMs"
              className="select"
              value={String(prefs.refreshMs)}
              onChange={(event) =>
                updatePrefs({ refreshMs: Number(event.target.value) })
              }
            >
              {REFRESH_OPTIONS.map((ms) => (
                <option key={ms} value={String(ms)}>
                  {ms === 0
                    ? t("settings.refreshOff")
                    : t("settings.refreshSeconds", { seconds: ms / 1000 })}
                </option>
              ))}
            </select>
          </div>

          <div style={{ display: "grid", gap: "0.65rem" }}>
            <div style={{ display: "flex", alignItems: "center", gap: "0.6rem" }}>
              <input
                id={smoothId}
                name="chartSmooth"
                type="checkbox"
                checked={prefs.chartSmooth}
                onChange={(event) => updatePrefs({ chartSmooth: event.target.checked })}
              />
              <label htmlFor={smoothId} style={{ fontSize: "0.92rem", cursor: "pointer" }}>
                {t("settings.chartSmooth")}
              </label>
            </div>

            <div style={{ display: "flex", alignItems: "center", gap: "0.6rem" }}>
              <input
                id={animateId}
                name="chartAnimate"
                type="checkbox"
                checked={prefs.chartAnimate}
                onChange={(event) => updatePrefs({ chartAnimate: event.target.checked })}
              />
              <label htmlFor={animateId} style={{ fontSize: "0.92rem", cursor: "pointer" }}>
                {t("settings.chartAnimate")}
              </label>
            </div>

            <div style={{ display: "flex", alignItems: "center", gap: "0.6rem" }}>
              <input
                id={silentId}
                name="notifSilent"
                type="checkbox"
                checked={prefs.notifSilent}
                onChange={(event) => updatePrefs({ notifSilent: event.target.checked })}
              />
              <label
                htmlFor={silentId}
                style={{
                  fontSize: "0.92rem",
                  cursor: "pointer",
                  display: "inline-flex",
                  alignItems: "center",
                  gap: "0.4rem",
                }}
              >
                <BellSlash size={15} aria-hidden="true" />
                <span>{t("settings.notifSilent")}</span>
              </label>
            </div>
          </div>
        </fieldset>
      </section>

      {/* Local Alert Thresholds */}
      <section className="glass-card">
        <fieldset style={{ border: 0, margin: 0, padding: 0, display: "grid", gap: "1rem" }}>
          <legend
            style={{
              display: "flex",
              alignItems: "center",
              gap: "0.5rem",
              fontSize: "1.05rem",
              fontWeight: 700,
              marginBottom: "0.25rem",
            }}
          >
            <Sliders size={18} aria-hidden="true" />
            <span>{t("settings.thresholdsSection")}</span>
          </legend>

          <div
            style={{
              display: "grid",
              gridTemplateColumns: "repeat(auto-fit, minmax(210px, 1fr))",
              gap: "1rem",
            }}
          >
            <div style={{ display: "grid", gap: "0.35rem" }}>
              <label htmlFor={co2WarnId} style={{ fontSize: "0.875rem", fontWeight: 600 }}>
                {t("settings.co2Warn")}
              </label>
              <input
                id={co2WarnId}
                name="co2Warn"
                type="number"
                className="input tabular"
                min={300}
                max={10000}
                step={50}
                aria-invalid={co2OrderInvalid || undefined}
                value={draft.co2Warn}
                onChange={(e) => handleThresholdChange("co2Warn", e.target.value)}
                onBlur={() => handleThresholdBlur("co2Warn")}
              />
            </div>

            <div style={{ display: "grid", gap: "0.35rem" }}>
              <label htmlFor={co2CritId} style={{ fontSize: "0.875rem", fontWeight: 600 }}>
                {t("settings.co2Crit")}
              </label>
              <input
                id={co2CritId}
                name="co2Crit"
                type="number"
                className="input tabular"
                min={300}
                max={10000}
                step={50}
                aria-invalid={co2OrderInvalid || undefined}
                value={draft.co2Crit}
                onChange={(e) => handleThresholdChange("co2Crit", e.target.value)}
                onBlur={() => handleThresholdBlur("co2Crit")}
              />
            </div>

            <div style={{ display: "grid", gap: "0.35rem" }}>
              <label htmlFor={tempMinId} style={{ fontSize: "0.875rem", fontWeight: 600 }}>
                {t("settings.tempMin")}
              </label>
              <input
                id={tempMinId}
                name="tempMin"
                type="number"
                className="input tabular"
                min={-20}
                max={80}
                step={0.5}
                aria-invalid={tempOrderInvalid || undefined}
                value={draft.tempMin}
                onChange={(e) => handleThresholdChange("tempMin", e.target.value)}
                onBlur={() => handleThresholdBlur("tempMin")}
              />
            </div>

            <div style={{ display: "grid", gap: "0.35rem" }}>
              <label htmlFor={tempMaxId} style={{ fontSize: "0.875rem", fontWeight: 600 }}>
                {t("settings.tempMax")}
              </label>
              <input
                id={tempMaxId}
                name="tempMax"
                type="number"
                className="input tabular"
                min={-20}
                max={80}
                step={0.5}
                aria-invalid={tempOrderInvalid || undefined}
                value={draft.tempMax}
                onChange={(e) => handleThresholdChange("tempMax", e.target.value)}
                onBlur={() => handleThresholdBlur("tempMax")}
              />
            </div>

            <div style={{ display: "grid", gap: "0.35rem" }}>
              <label htmlFor={rhMinId} style={{ fontSize: "0.875rem", fontWeight: 600 }}>
                {t("settings.rhMin")}
              </label>
              <input
                id={rhMinId}
                name="rhMin"
                type="number"
                className="input tabular"
                min={0}
                max={100}
                step={1}
                aria-invalid={rhOrderInvalid || undefined}
                value={draft.rhMin}
                onChange={(e) => handleThresholdChange("rhMin", e.target.value)}
                onBlur={() => handleThresholdBlur("rhMin")}
              />
            </div>

            <div style={{ display: "grid", gap: "0.35rem" }}>
              <label htmlFor={rhMaxId} style={{ fontSize: "0.875rem", fontWeight: 600 }}>
                {t("settings.rhMax")}
              </label>
              <input
                id={rhMaxId}
                name="rhMax"
                type="number"
                className="input tabular"
                min={0}
                max={100}
                step={1}
                aria-invalid={rhOrderInvalid || undefined}
                value={draft.rhMax}
                onChange={(e) => handleThresholdChange("rhMax", e.target.value)}
                onBlur={() => handleThresholdBlur("rhMax")}
              />
            </div>
          </div>

          {(co2OrderInvalid || tempOrderInvalid || rhOrderInvalid) && (
            <p
              role="status"
              style={{ margin: 0, fontSize: "0.85rem", color: "var(--warn)" }}
            >
              {isVi
                ? "Lưu ý: Ngưỡng tối đa / nguy hiểm nên lớn hơn ngưỡng tối thiểu / cảnh báo."
                : "Note: Critical / Max thresholds should be greater than Warning / Min thresholds."}
            </p>
          )}
        </fieldset>
      </section>

      {/* Storage Actions */}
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
        <div>
          <h2 style={{ margin: 0, fontSize: "1.05rem" }}>
            {isVi ? "Lưu trữ trình duyệt (localStorage)" : "Browser Storage"}
          </h2>
          <p
            style={{
              margin: "0.2rem 0 0",
              fontSize: "0.85rem",
              color: "var(--text-secondary)",
            }}
          >
            {isVi
              ? "Khôi phục tùy chọn mặc định hoặc đặt lại bố cục lưới bảng điều khiển."
              : "Restore default preferences or clear saved dashboard widget positions."}
          </p>
        </div>

        <div style={{ display: "flex", flexWrap: "wrap", gap: "0.6rem" }}>
          <button type="button" className="btn" onClick={handleResetWidgets}>
            <Layout size={16} weight="bold" aria-hidden="true" />
            <span>{t("home.resetLayout")}</span>
          </button>
          <button type="button" className="btn btn--primary" onClick={handleResetPrefs}>
            <ArrowCounterClockwise size={16} weight="bold" aria-hidden="true" />
            <span>{t("settings.resetButton")}</span>
          </button>
        </div>
      </section>
    </div>
  );
}
