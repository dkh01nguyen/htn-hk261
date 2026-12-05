import { useQuery, type UseQueryResult } from "@tanstack/react-query";
import {
  fetchAlerts,
  fetchHealth,
  fetchOverview,
  fetchStationDetail,
  fetchStations,
  fetchStationStatus,
  fetchStationTelemetry,
} from "./client";
import type {
  AlertsQueryParams,
  AlertsResponse,
  HealthResponse,
  OverviewResponse,
  StationDetail,
  StationsListResponse,
  StationsQueryParams,
  StatusHistoryResponse,
  TelemetryQueryParams,
  TelemetrySeriesResponse,
} from "./types";

export const queryKeys = {
  health: ["health"] as const,
  overview: ["overview"] as const,
  stations: (params: StationsQueryParams) => ["stations", params] as const,
  stationDetail: (nodeId: string) => ["station", nodeId] as const,
  stationTelemetry: (nodeId: string, params: TelemetryQueryParams) =>
    ["station-telemetry", nodeId, params] as const,
  stationStatus: (nodeId: string, limit: number) =>
    ["station-status", nodeId, limit] as const,
  alerts: (params: AlertsQueryParams) => ["alerts", params] as const,
};

export function useHealthQuery(
  refetchInterval?: number | false,
): UseQueryResult<HealthResponse> {
  return useQuery({
    queryKey: queryKeys.health,
    queryFn: ({ signal }) => fetchHealth(signal),
    refetchInterval,
  });
}

export function useOverviewQuery(
  refetchInterval?: number | false,
): UseQueryResult<OverviewResponse> {
  return useQuery({
    queryKey: queryKeys.overview,
    queryFn: ({ signal }) => fetchOverview(signal),
    refetchInterval,
  });
}

export function useStationsQuery(
  params: StationsQueryParams = {},
  refetchInterval?: number | false,
): UseQueryResult<StationsListResponse> {
  return useQuery({
    queryKey: queryKeys.stations(params),
    queryFn: ({ signal }) => fetchStations(params, signal),
    refetchInterval,
  });
}

export function useStationDetailQuery(
  nodeId: string,
  refetchInterval?: number | false,
): UseQueryResult<StationDetail> {
  return useQuery({
    queryKey: queryKeys.stationDetail(nodeId),
    queryFn: ({ signal }) => fetchStationDetail(nodeId, signal),
    enabled: Boolean(nodeId),
    refetchInterval,
  });
}

export function useStationTelemetryQuery(
  nodeId: string,
  params: TelemetryQueryParams = {},
  refetchInterval?: number | false,
): UseQueryResult<TelemetrySeriesResponse> {
  return useQuery({
    queryKey: queryKeys.stationTelemetry(nodeId, params),
    queryFn: ({ signal }) => fetchStationTelemetry(nodeId, params, signal),
    enabled: Boolean(nodeId),
    refetchInterval,
  });
}

export function useStationStatusQuery(
  nodeId: string,
  limit = 100,
  refetchInterval?: number | false,
): UseQueryResult<StatusHistoryResponse> {
  return useQuery({
    queryKey: queryKeys.stationStatus(nodeId, limit),
    queryFn: ({ signal }) => fetchStationStatus(nodeId, limit, signal),
    enabled: Boolean(nodeId),
    refetchInterval,
  });
}

export function useAlertsQuery(
  params: AlertsQueryParams = {},
  refetchInterval?: number | false,
): UseQueryResult<AlertsResponse> {
  return useQuery({
    queryKey: queryKeys.alerts(params),
    queryFn: ({ signal }) => fetchAlerts(params, signal),
    refetchInterval,
  });
}
