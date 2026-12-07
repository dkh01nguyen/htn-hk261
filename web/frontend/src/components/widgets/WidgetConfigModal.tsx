import { useEffect, useId, useState, type FormEvent } from "react";
import type { StationSummary } from "../../api/types";
import { usePrefs } from "../../context/PrefsContext";
import { Modal } from "../ui/Modal";
import {
  getWidgetCatalogEntry,
  type WidgetConfig,
  type WidgetInstance,
  type WidgetType,
} from "./WidgetRegistry";

export interface WidgetConfigModalProps {
  open: boolean;
  widget: WidgetInstance | null;
  stations: StationSummary[];
  onClose: () => void;
  onSave: (widgetId: string, config: WidgetConfig) => void;
}

function supportsStationSelector(type: WidgetType): boolean {
  return (
    type === "kpi_co2" ||
    type === "kpi_temp" ||
    type === "kpi_humidity" ||
    type === "kpi_rssi" ||
    type === "chart_timeseries" ||
    type === "sys_tinyml_status"
  );
}

function supportsChartOptions(type: WidgetType): boolean {
  return type === "chart_timeseries";
}

export function WidgetConfigModal({
  open,
  widget,
  stations,
  onClose,
  onSave,
}: WidgetConfigModalProps) {
  const { prefs, t } = usePrefs();
  const isVi = prefs.language === "vi";

  const formId = useId();
  const titleInputId = useId();
  const stationSelectId = useId();
  const rangeSelectId = useId();
  const sensorSelectId = useId();

  const [title, setTitle] = useState("");
  const [stationId, setStationId] = useState("");
  const [range, setRange] = useState<NonNullable<WidgetConfig["range"]>>("24h");
  const [sensor, setSensor] = useState<NonNullable<WidgetConfig["sensor"]>>("all");

  useEffect(() => {
    if (!widget) return;
    setTitle(widget.config.title ?? "");
    setStationId(widget.config.stationId ?? "");
    setRange(widget.config.range ?? "24h");
    setSensor(widget.config.sensor ?? "all");
  }, [widget, open]);

  const entry = widget ? getWidgetCatalogEntry(widget.type) : undefined;
  const defaultTitle = entry ? (isVi ? entry.titleVi : entry.titleEn) : "";

  const handleSubmit = (event: FormEvent<HTMLFormElement>) => {
    event.preventDefault();
    if (!widget) return;

    const nextConfig: WidgetConfig = {};
    const trimmedTitle = title.trim();
    if (trimmedTitle) {
      nextConfig.title = trimmedTitle;
    }
    if (supportsStationSelector(widget.type) && stationId) {
      nextConfig.stationId = stationId;
    }
    if (supportsChartOptions(widget.type)) {
      nextConfig.range = range;
      nextConfig.sensor = sensor;
    }

    onSave(widget.id, nextConfig);
    onClose();
  };

  return (
    <Modal
      open={open}
      onClose={onClose}
      title={isVi ? "Cấu hình tiện ích" : "Configure Widget"}
      footer={
        <>
          <button type="button" className="btn" onClick={onClose}>
            {t("common.cancel")}
          </button>
          <button type="submit" form={formId} className="btn btn--primary">
            {t("common.confirm")}
          </button>
        </>
      }
    >
      {widget ? (
        <form
          id={formId}
          onSubmit={handleSubmit}
          style={{ display: "grid", gap: "1rem" }}
        >
          <div style={{ display: "grid", gap: "0.35rem" }}>
            <label
              htmlFor={titleInputId}
              style={{ fontSize: "0.875rem", fontWeight: 600 }}
            >
              {isVi ? "Tiêu đề hiển thị" : "Custom Title"}
            </label>
            <input
              id={titleInputId}
              name="title"
              type="text"
              className="input"
              maxLength={80}
              value={title}
              onChange={(e) => setTitle(e.target.value)}
              placeholder={defaultTitle}
            />
          </div>

          {supportsStationSelector(widget.type) ? (
            <div style={{ display: "grid", gap: "0.35rem" }}>
              <label
                htmlFor={stationSelectId}
                style={{ fontSize: "0.875rem", fontWeight: 600 }}
              >
                {isVi ? "Nguồn trạm" : "Station Source"}
              </label>
              <select
                id={stationSelectId}
                name="stationId"
                className="select"
                value={stationId}
                onChange={(e) => setStationId(e.target.value)}
              >
                <option value="">
                  {widget.type === "chart_timeseries"
                    ? isVi
                      ? "Tự động (trạm đầu tiên)"
                      : "Auto (first station)"
                    : isVi
                      ? "Trung bình toàn mạng"
                      : "Fleet average"}
                </option>
                {stations.map((s) => (
                  <option key={s.node_id} value={s.node_id}>
                    {s.node_id} ({s.online ? t("common.online") : t("common.offline")})
                  </option>
                ))}
              </select>
            </div>
          ) : null}

          {supportsChartOptions(widget.type) ? (
            <>
              <div style={{ display: "grid", gap: "0.35rem" }}>
                <label
                  htmlFor={rangeSelectId}
                  style={{ fontSize: "0.875rem", fontWeight: 600 }}
                >
                  {t("stationDetail.range")}
                </label>
                <select
                  id={rangeSelectId}
                  name="range"
                  className="select"
                  value={range}
                  onChange={(e) =>
                    setRange(e.target.value as NonNullable<WidgetConfig["range"]>)
                  }
                >
                  <option value="1h">{t("stationDetail.ranges.1h")}</option>
                  <option value="6h">{t("stationDetail.ranges.6h")}</option>
                  <option value="24h">{t("stationDetail.ranges.24h")}</option>
                  <option value="7d">{t("stationDetail.ranges.7d")}</option>
                </select>
              </div>

              <div style={{ display: "grid", gap: "0.35rem" }}>
                <label
                  htmlFor={sensorSelectId}
                  style={{ fontSize: "0.875rem", fontWeight: 600 }}
                >
                  {isVi ? "Kênh cảm biến" : "Sensor Series"}
                </label>
                <select
                  id={sensorSelectId}
                  name="sensor"
                  className="select"
                  value={sensor}
                  onChange={(e) =>
                    setSensor(e.target.value as NonNullable<WidgetConfig["sensor"]>)
                  }
                >
                  <option value="all">
                    {isVi ? "Tất cả (CO2 + Nhiệt độ + Độ ẩm)" : "All (CO2 + Temp + Humidity)"}
                  </option>
                  <option value="co2">{t("stations.columns.co2")}</option>
                  <option value="temp">{t("stations.columns.temperature")}</option>
                  <option value="rh">{t("stations.columns.humidity")}</option>
                </select>
              </div>
            </>
          ) : null}
        </form>
      ) : null}
    </Modal>
  );
}
