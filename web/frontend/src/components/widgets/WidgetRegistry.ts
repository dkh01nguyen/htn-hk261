export type WidgetType =
  | "sys_stations_count"
  | "kpi_co2"
  | "kpi_temp"
  | "kpi_humidity"
  | "kpi_rssi"
  | "sys_records_count"
  | "sys_alerts_count"
  | "chart_timeseries"
  | "sys_station_list"
  | "sys_tinyml_status"
  | "sys_alerts_list"
  | "action_refresh"
  | "action_settings"
  | "misc_datetime";

export type WidgetCategory = "telemetry" | "system" | "actions" | "misc";

export interface WidgetConfig {
  stationId?: string;
  range?: "1h" | "6h" | "24h" | "7d";
  sensor?: "all" | "co2" | "temp" | "rh";
  title?: string;
}

export interface WidgetInstance {
  id: string;
  type: WidgetType;
  x: number;
  y: number;
  w: number;
  h: number;
  minW?: number;
  minH?: number;
  config: WidgetConfig;
}

export interface WidgetCatalogEntry {
  type: WidgetType;
  category: WidgetCategory;
  titleEn: string;
  titleVi: string;
  descEn: string;
  descVi: string;
  defaultW: number;
  defaultH: number;
  minW: number;
  minH: number;
  defaultConfig: WidgetConfig;
}

export const WIDGETS_STORAGE_KEY = "miotgarden_widgets_v1";

export const WIDGET_CATALOG: WidgetCatalogEntry[] = [
  {
    type: "sys_stations_count",
    category: "system",
    titleEn: "Stations Online",
    titleVi: "Trạm trực tuyến",
    descEn: "Online vs offline greenhouse station count.",
    descVi: "Số lượng trạm trực tuyến và ngoại tuyến.",
    defaultW: 3,
    defaultH: 2,
    minW: 2,
    minH: 2,
    defaultConfig: {},
  },
  {
    type: "kpi_co2",
    category: "telemetry",
    titleEn: "CO2 Concentration",
    titleVi: "Nồng độ CO2",
    descEn: "Latest CO2 reading (ppm) with threshold indicator.",
    descVi: "Chỉ số CO2 mới nhất (ppm) kèm mức cảnh báo.",
    defaultW: 3,
    defaultH: 2,
    minW: 2,
    minH: 2,
    defaultConfig: {},
  },
  {
    type: "kpi_temp",
    category: "telemetry",
    titleEn: "Temperature",
    titleVi: "Nhiệt độ",
    descEn: "Latest ambient temperature (°C) with threshold status.",
    descVi: "Nhiệt độ môi trường mới nhất (°C) theo ngưỡng.",
    defaultW: 3,
    defaultH: 2,
    minW: 2,
    minH: 2,
    defaultConfig: {},
  },
  {
    type: "kpi_humidity",
    category: "telemetry",
    titleEn: "Relative Humidity",
    titleVi: "Độ ẩm tương đối",
    descEn: "Latest relative humidity (%) with range indicator.",
    descVi: "Độ ẩm không khí mới nhất (%) theo ngưỡng.",
    defaultW: 3,
    defaultH: 2,
    minW: 2,
    minH: 2,
    defaultConfig: {},
  },
  {
    type: "kpi_rssi",
    category: "telemetry",
    titleEn: "Wi-Fi RSSI",
    titleVi: "Tín hiệu RSSI",
    descEn: "Latest Wi-Fi signal strength (dBm) for a station or fleet.",
    descVi: "Cường độ tín hiệu Wi-Fi (dBm) của trạm hoặc toàn mạng.",
    defaultW: 3,
    defaultH: 2,
    minW: 2,
    minH: 2,
    defaultConfig: {},
  },
  {
    type: "sys_records_count",
    category: "system",
    titleEn: "Telemetry Records",
    titleVi: "Tổng mẫu dữ liệu",
    descEn: "Total persisted samples and latest ingestion timestamp.",
    descVi: "Tổng số bản ghi đã lưu và thời điểm nhận gần nhất.",
    defaultW: 3,
    defaultH: 2,
    minW: 2,
    minH: 2,
    defaultConfig: {},
  },
  {
    type: "sys_alerts_count",
    category: "system",
    titleEn: "Active Alerts",
    titleVi: "Cảnh báo hiện tại",
    descEn: "Combined hardware anomalies and local threshold breaches.",
    descVi: "Tổng hợp bất thường phần cứng và vượt ngưỡng cục bộ.",
    defaultW: 4,
    defaultH: 2,
    minW: 2,
    minH: 2,
    defaultConfig: {},
  },
  {
    type: "chart_timeseries",
    category: "telemetry",
    titleEn: "Telemetry Trend Chart",
    titleVi: "Biểu đồ xu hướng",
    descEn: "Interactive multi-series ECharts history for CO2, temperature, and humidity.",
    descVi: "Biểu đồ ECharts tương tác cho CO2, nhiệt độ và độ ẩm.",
    defaultW: 8,
    defaultH: 5,
    minW: 4,
    minH: 4,
    defaultConfig: { range: "24h", sensor: "all" },
  },
  {
    type: "sys_station_list",
    category: "system",
    titleEn: "Station Directory",
    titleVi: "Danh sách trạm",
    descEn: "Quick status list of greenhouse stations linking to details.",
    descVi: "Danh sách nhanh trạng thái các trạm dẫn tới trang chi tiết.",
    defaultW: 12,
    defaultH: 4,
    minW: 4,
    minH: 3,
    defaultConfig: {},
  },
  {
    type: "sys_tinyml_status",
    category: "system",
    titleEn: "TinyML Anomaly Detection",
    titleVi: "Phát hiện bất thường TinyML",
    descEn: "Live 5-class physiological state (0..4), anomaly boolean, and class distribution.",
    descVi: "Trạng thái sinh lý 5 nhãn (0..4), cờ bất thường và phân bố mẫu.",
    defaultW: 12,
    defaultH: 3,
    minW: 4,
    minH: 2,
    defaultConfig: {},
  },
  {
    type: "sys_alerts_list",
    category: "system",
    titleEn: "Alert Feed",
    titleVi: "Nhật ký cảnh báo",
    descEn: "Live stream of hardware anomalies and local threshold alerts.",
    descVi: "Danh sách trực tiếp bất thường cảm biến và cảnh báo ngưỡng.",
    defaultW: 4,
    defaultH: 3,
    minW: 3,
    minH: 3,
    defaultConfig: {},
  },
  {
    type: "action_refresh",
    category: "actions",
    titleEn: "Quick Refresh",
    titleVi: "Làm mới nhanh",
    descEn: "Trigger immediate data sync and monitor polling interval.",
    descVi: "Đồng bộ dữ liệu ngay lập tức và xem chu kỳ làm mới.",
    defaultW: 3,
    defaultH: 2,
    minW: 2,
    minH: 2,
    defaultConfig: {},
  },
  {
    type: "action_settings",
    category: "actions",
    titleEn: "Preferences Shortcut",
    titleVi: "Lối tắt cài đặt",
    descEn: "Summary of active client preferences and link to Settings.",
    descVi: "Tóm tắt tùy chọn hiện tại và liên kết tới trang Cài đặt.",
    defaultW: 3,
    defaultH: 2,
    minW: 2,
    minH: 2,
    defaultConfig: {},
  },
  {
    type: "misc_datetime",
    category: "misc",
    titleEn: "Local Clock",
    titleVi: "Đồng hồ địa phương",
    descEn: "Live local clock with date and browser timezone.",
    descVi: "Đồng hồ thời gian thực kèm ngày và múi giờ cục bộ.",
    defaultW: 3,
    defaultH: 2,
    minW: 2,
    minH: 2,
    defaultConfig: {},
  },
];

const CATALOG_MAP = new Map<WidgetType, WidgetCatalogEntry>(
  WIDGET_CATALOG.map((entry) => [entry.type, entry]),
);

const VALID_RANGES = new Set<NonNullable<WidgetConfig["range"]>>(["1h", "6h", "24h", "7d"]);
const VALID_SENSORS = new Set<NonNullable<WidgetConfig["sensor"]>>(["all", "co2", "temp", "rh"]);

export const DEFAULT_WIDGETS: WidgetInstance[] = [
  {
    id: "w-sys-stations",
    type: "sys_stations_count",
    x: 0,
    y: 0,
    w: 3,
    h: 2,
    minW: 2,
    minH: 2,
    config: {},
  },
  {
    id: "w-kpi-co2",
    type: "kpi_co2",
    x: 3,
    y: 0,
    w: 3,
    h: 2,
    minW: 2,
    minH: 2,
    config: {},
  },
  {
    id: "w-kpi-temp",
    type: "kpi_temp",
    x: 6,
    y: 0,
    w: 3,
    h: 2,
    minW: 2,
    minH: 2,
    config: {},
  },
  {
    id: "w-kpi-humidity",
    type: "kpi_humidity",
    x: 9,
    y: 0,
    w: 3,
    h: 2,
    minW: 2,
    minH: 2,
    config: {},
  },
  {
    id: "w-chart-main",
    type: "chart_timeseries",
    x: 0,
    y: 2,
    w: 8,
    h: 5,
    minW: 4,
    minH: 4,
    config: { range: "24h", sensor: "all" },
  },
  {
    id: "w-sys-alerts-count",
    type: "sys_alerts_count",
    x: 8,
    y: 2,
    w: 4,
    h: 2,
    minW: 2,
    minH: 2,
    config: {},
  },
  {
    id: "w-sys-alerts-list",
    type: "sys_alerts_list",
    x: 8,
    y: 4,
    w: 4,
    h: 3,
    minW: 3,
    minH: 3,
    config: {},
  },
  {
    id: "w-sys-tinyml",
    type: "sys_tinyml_status",
    x: 0,
    y: 7,
    w: 12,
    h: 3,
    minW: 4,
    minH: 2,
    config: {},
  },
  {
    id: "w-sys-station-list",
    type: "sys_station_list",
    x: 0,
    y: 10,
    w: 12,
    h: 4,
    minW: 4,
    minH: 3,
    config: {},
  },
];

const LEGACY_DEFAULT_IDS = new Set([
  "w-sys-stations",
  "w-kpi-co2",
  "w-kpi-temp",
  "w-kpi-humidity",
  "w-chart-main",
  "w-sys-alerts-count",
  "w-sys-alerts-list",
  "w-sys-station-list",
]);

function cloneWidgets(widgets: WidgetInstance[]): WidgetInstance[] {
  return widgets.map((w) => ({
    ...w,
    config: { ...w.config },
  }));
}

export function getWidgetCatalogEntry(type: WidgetType): WidgetCatalogEntry | undefined {
  return CATALOG_MAP.get(type);
}

export function getWidgetTitle(widget: WidgetInstance, language: "en" | "vi"): string {
  const custom = widget.config.title?.trim();
  if (custom) return custom;
  const entry = CATALOG_MAP.get(widget.type);
  if (!entry) return widget.type;
  return language === "vi" ? entry.titleVi : entry.titleEn;
}

function isWidgetType(value: unknown): value is WidgetType {
  return typeof value === "string" && CATALOG_MAP.has(value as WidgetType);
}

function sanitizeConfig(raw: unknown, fallback: WidgetConfig): WidgetConfig {
  if (!raw || typeof raw !== "object") {
    return { ...fallback };
  }
  const obj = raw as Record<string, unknown>;
  const config: WidgetConfig = {};
  if (typeof obj.stationId === "string" && obj.stationId.trim().length > 0) {
    config.stationId = obj.stationId.trim();
  }
  if (
    typeof obj.range === "string" &&
    VALID_RANGES.has(obj.range as NonNullable<WidgetConfig["range"]>)
  ) {
    config.range = obj.range as WidgetConfig["range"];
  } else if (fallback.range) {
    config.range = fallback.range;
  }
  if (
    typeof obj.sensor === "string" &&
    VALID_SENSORS.has(obj.sensor as NonNullable<WidgetConfig["sensor"]>)
  ) {
    config.sensor = obj.sensor as WidgetConfig["sensor"];
  } else if (fallback.sensor) {
    config.sensor = fallback.sensor;
  }
  if (typeof obj.title === "string" && obj.title.trim().length > 0) {
    config.title = obj.title.trim().slice(0, 80);
  }
  return config;
}

function sanitizeWidget(raw: unknown): WidgetInstance | null {
  if (!raw || typeof raw !== "object") return null;
  const obj = raw as Record<string, unknown>;
  if (typeof obj.id !== "string" || obj.id.trim().length === 0) return null;
  if (!isWidgetType(obj.type)) return null;

  const entry = CATALOG_MAP.get(obj.type);
  if (!entry) return null;

  const x = typeof obj.x === "number" && Number.isFinite(obj.x) && obj.x >= 0 ? Math.floor(obj.x) : 0;
  const y = typeof obj.y === "number" && Number.isFinite(obj.y) && obj.y >= 0 ? Math.floor(obj.y) : 0;
  const w =
    typeof obj.w === "number" && Number.isFinite(obj.w) && obj.w >= 1
      ? Math.min(12, Math.max(entry.minW, Math.floor(obj.w)))
      : entry.defaultW;
  const h =
    typeof obj.h === "number" && Number.isFinite(obj.h) && obj.h >= 1
      ? Math.max(entry.minH, Math.floor(obj.h))
      : entry.defaultH;
  const minW =
    typeof obj.minW === "number" && Number.isFinite(obj.minW) && obj.minW >= 1
      ? Math.floor(obj.minW)
      : entry.minW;
  const minH =
    typeof obj.minH === "number" && Number.isFinite(obj.minH) && obj.minH >= 1
      ? Math.floor(obj.minH)
      : entry.minH;

  return {
    id: obj.id.trim(),
    type: obj.type,
    x: Math.min(12 - Math.min(w, 12), x),
    y,
    w,
    h,
    minW,
    minH,
    config: sanitizeConfig(obj.config, entry.defaultConfig),
  };
}

export function loadWidgets(): WidgetInstance[] {
  if (typeof window === "undefined") {
    return cloneWidgets(DEFAULT_WIDGETS);
  }
  try {
    const raw = window.localStorage.getItem(WIDGETS_STORAGE_KEY);
    if (!raw) {
      return cloneWidgets(DEFAULT_WIDGETS);
    }
    const parsed: unknown = JSON.parse(raw);
    if (!Array.isArray(parsed)) {
      return cloneWidgets(DEFAULT_WIDGETS);
    }
    if (parsed.length === 0) {
      return [];
    }
    const seenIds = new Set<string>();
    const valid: WidgetInstance[] = [];
    for (const item of parsed) {
      const sanitized = sanitizeWidget(item);
      if (sanitized && !seenIds.has(sanitized.id)) {
        seenIds.add(sanitized.id);
        valid.push(sanitized);
      }
    }
    if (valid.length === 0) {
      return cloneWidgets(DEFAULT_WIDGETS);
    }
    const isUnmodifiedLegacyDefault =
      valid.length === LEGACY_DEFAULT_IDS.size &&
      valid.every((item) => LEGACY_DEFAULT_IDS.has(item.id));
    if (isUnmodifiedLegacyDefault) {
      return cloneWidgets(DEFAULT_WIDGETS);
    }
    return valid;
  } catch {
    return cloneWidgets(DEFAULT_WIDGETS);
  }
}

export function saveWidgets(widgets: WidgetInstance[]): void {
  if (typeof window === "undefined") return;
  try {
    window.localStorage.setItem(WIDGETS_STORAGE_KEY, JSON.stringify(widgets));
  } catch {
    // ignore storage write failures in restricted browsing modes
  }
}

export function resetWidgets(): WidgetInstance[] {
  const defaults = cloneWidgets(DEFAULT_WIDGETS);
  saveWidgets(defaults);
  return defaults;
}

export function createWidgetInstance(
  type: WidgetType,
  existingWidgets: WidgetInstance[],
): WidgetInstance {
  const entry = CATALOG_MAP.get(type);
  const defaultW = entry?.defaultW ?? 4;
  const defaultH = entry?.defaultH ?? 3;
  const minW = entry?.minW ?? 2;
  const minH = entry?.minH ?? 2;

  const maxY = existingWidgets.reduce(
    (max, item) => Math.max(max, item.y + item.h),
    0,
  );

  const uniqueSuffix =
    typeof crypto !== "undefined" && typeof crypto.randomUUID === "function"
      ? crypto.randomUUID().slice(0, 8)
      : `${Date.now().toString(36)}-${Math.random().toString(36).slice(2, 6)}`;

  return {
    id: `w-${type}-${uniqueSuffix}`,
    type,
    x: 0,
    y: maxY,
    w: defaultW,
    h: defaultH,
    minW,
    minH,
    config: entry ? { ...entry.defaultConfig } : {},
  };
}
