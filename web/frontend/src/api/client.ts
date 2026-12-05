import type {
  AlertsQueryParams,
  AlertsResponse,
  ExportOptions,
  HealthResponse,
  OverviewResponse,
  StationDetail,
  StationsListResponse,
  StationsQueryParams,
  StatusHistoryResponse,
  TelemetryQueryParams,
  TelemetrySeriesResponse,
} from "./types";

export class ApiError extends Error {
  readonly status: number;
  readonly detail: string;

  constructor(status: number, detail: string) {
    super(detail);
    this.name = "ApiError";
    this.status = status;
    this.detail = detail;
  }
}

async function apiGet<T>(path: string, signal?: AbortSignal): Promise<T> {
  const response = await fetch(path, {
    method: "GET",
    headers: { Accept: "application/json" },
    signal,
  });

  if (!response.ok) {
    let detail = `HTTP ${response.status}`;
    try {
      const data = (await response.json()) as { detail?: unknown };
      if (typeof data?.detail === "string" && data.detail.trim()) {
        detail = data.detail;
      }
    } catch {
      // keep default HTTP status message
    }
    throw new ApiError(response.status, detail);
  }

  return (await response.json()) as T;
}

function buildSearchParams(entries: Record<string, string | number | boolean | undefined | null>): string {
  const params = new URLSearchParams();
  for (const [key, value] of Object.entries(entries)) {
    if (value !== undefined && value !== null && value !== "") {
      params.set(key, String(value));
    }
  }
  const qs = params.toString();
  return qs ? `?${qs}` : "";
}

export function fetchHealth(signal?: AbortSignal): Promise<HealthResponse> {
  return apiGet<HealthResponse>("/api/health", signal);
}

export function fetchOverview(signal?: AbortSignal): Promise<OverviewResponse> {
  return apiGet<OverviewResponse>("/api/overview", signal);
}

export function fetchStations(
  params: StationsQueryParams = {},
  signal?: AbortSignal,
): Promise<StationsListResponse> {
  const qs = buildSearchParams({
    search: params.search,
    status: params.status,
    sort_by: params.sort_by,
    sort_dir: params.sort_dir,
  });
  return apiGet<StationsListResponse>(`/api/stations${qs}`, signal);
}

export function fetchStationDetail(
  nodeId: string,
  signal?: AbortSignal,
): Promise<StationDetail> {
  return apiGet<StationDetail>(`/api/stations/${encodeURIComponent(nodeId)}`, signal);
}

export function fetchStationTelemetry(
  nodeId: string,
  params: TelemetryQueryParams = {},
  signal?: AbortSignal,
): Promise<TelemetrySeriesResponse> {
  const qs = buildSearchParams({
    range: params.range,
    from: params.from,
    to: params.to,
    limit: params.limit,
  });
  return apiGet<TelemetrySeriesResponse>(
    `/api/stations/${encodeURIComponent(nodeId)}/telemetry${qs}`,
    signal,
  );
}

export function fetchStationStatus(
  nodeId: string,
  limit = 100,
  signal?: AbortSignal,
): Promise<StatusHistoryResponse> {
  const qs = buildSearchParams({ limit });
  return apiGet<StatusHistoryResponse>(
    `/api/stations/${encodeURIComponent(nodeId)}/status${qs}`,
    signal,
  );
}

export function fetchAlerts(
  params: AlertsQueryParams = {},
  signal?: AbortSignal,
): Promise<AlertsResponse> {
  const qs = buildSearchParams({
    range: params.range,
    node_id: params.node_id,
    limit: params.limit,
  });
  return apiGet<AlertsResponse>(`/api/alerts${qs}`, signal);
}

export function buildStationExportUrl(
  nodeId: string,
  options: ExportOptions = {},
): string {
  const qs = buildSearchParams({
    format: options.format ?? "csv",
    range: options.range ?? "24h",
    from: options.from,
    to: options.to,
    include_status: options.include_status ?? true,
    tz: options.tz ?? "+07:00",
  });
  return `/api/stations/${encodeURIComponent(nodeId)}/export${qs}`;
}
