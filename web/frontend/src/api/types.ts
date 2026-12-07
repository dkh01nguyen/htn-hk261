export type TimeRangeKey = "1h" | "6h" | "24h" | "7d" | "30d" | "all";

export type StationStatusFilter = "all" | "online" | "offline" | "alert";

export type TelemetryLabelName =
  | "OPTIMAL"
  | "STOMATAL_CLOSURE"
  | "FUNGAL_RISK"
  | "CO2_STARVATION"
  | "CO2_EXCESS";

export type StationSortField =
  | "node_id"
  | "last_seen_at"
  | "co2_ppm"
  | "temperature_c"
  | "humidity_rh"
  | "rssi"
  | "record_count"
  | "label";

export type SortDirection = "asc" | "desc";

export type AlertSeverity = "critical" | "warning" | "info";

export interface HealthResponse {
  status: string;
  db_exists: boolean;
  db_path: string;
  telemetry_count: number;
  station_count: number;
}

export interface TelemetryPoint {
  id?: number;
  received_at: string | number;
  node_id?: string;
  seq: number | null;
  uptime_s: number | null;
  rssi: number | null;
  label: number | null;
  label_name?: TelemetryLabelName | null;
  anomaly: boolean | null;
  anomaly_event: boolean | null;
  co2_ppm: number | null;
  temperature_c: number | null;
  humidity_rh: number | null;
  valid_co2: boolean | null;
  valid_th: boolean | null;
}

export interface StationSummary {
  node_id: string;
  online: boolean;
  ip: string | null;
  fw: string | null;
  last_seen_at: string | number | null;
  record_count: number;
  has_alert: boolean;
  latest: TelemetryPoint | null;
}

export interface StationStats24h {
  record_count_24h: number;
  co2_min: number | null;
  co2_max: number | null;
  co2_avg: number | null;
  temp_min: number | null;
  temp_max: number | null;
  temp_avg: number | null;
  rh_min: number | null;
  rh_max: number | null;
  rh_avg: number | null;
}

export interface StationDetail extends StationSummary {
  stats_24h: StationStats24h;
}

export interface StatusEvent {
  id: number;
  received_at: string | number;
  node_id: string;
  online: boolean | null;
  ip: string | null;
  fw: string | null;
  retained: boolean | null;
}

export interface AlertItem {
  id: string;
  node_id: string;
  severity: AlertSeverity;
  code: string;
  message: string;
  received_at: string | number;
  details: Record<string, unknown>;
}

export interface OverviewSummary {
  total_stations: number;
  online_stations: number;
  offline_stations: number;
  total_records: number;
  active_anomalies: number;
  latest_received_at: string | number | null;
}

export interface OverviewResponse {
  summary: OverviewSummary;
  stations: StationSummary[];
  recent_telemetry: TelemetryPoint[];
  recent_alerts: AlertItem[];
}

export interface StationsListResponse {
  items: StationSummary[];
  total: number;
}

export interface TelemetrySeriesResponse {
  node_id: string;
  range: string;
  count: number;
  points: TelemetryPoint[];
}

export interface StatusHistoryResponse {
  node_id: string;
  items: StatusEvent[];
}

export interface AlertsResponse {
  items: AlertItem[];
}

export interface StationsQueryParams {
  search?: string;
  status?: StationStatusFilter;
  sort_by?: StationSortField;
  sort_dir?: SortDirection;
}

export interface TelemetryQueryParams {
  range?: TimeRangeKey;
  from?: string;
  to?: string;
  limit?: number;
}

export interface AlertsQueryParams {
  range?: TimeRangeKey;
  node_id?: string;
  limit?: number;
}

export interface ExportOptions {
  format?: "csv" | "json";
  range?: TimeRangeKey;
  from?: string;
  to?: string;
  include_status?: boolean;
  tz?: string;
}
