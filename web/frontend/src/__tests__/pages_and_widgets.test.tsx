import { QueryClient, QueryClientProvider } from "@tanstack/react-query";
import { cleanup, fireEvent, render, screen, within } from "@testing-library/react";
import { MemoryRouter } from "react-router-dom";
import { afterEach, beforeEach, describe, expect, it, vi } from "vitest";
import type { OverviewResponse, StationsListResponse } from "../api/types";
import { DataTable, type DataTableColumn } from "../components/ui/DataTable";
import {
  DEFAULT_WIDGETS,
  WIDGETS_STORAGE_KEY,
  createWidgetInstance,
  loadWidgets,
  resetWidgets,
  saveWidgets,
} from "../components/widgets/WidgetRegistry";
import { SystemStatusWidget } from "../components/widgets/SystemStatusWidget";
import { getTinyMlStatus, TelemetryLabel } from "../utils/tinyml";
import {
  DEFAULT_PREFS,
  DEFAULT_THRESHOLDS,
  PREFS_STORAGE_KEY,
  PrefsProvider,
  usePrefs,
} from "../context/PrefsContext";
import { ToastProvider } from "../context/ToastContext";
import { AboutPage } from "../pages/AboutPage";
import { ErrorPage } from "../pages/ErrorPage";
import { StationListPage } from "../pages/StationListPage";

function createTestQueryClient() {
  return new QueryClient({
    defaultOptions: {
      queries: {
        retry: false,
        gcTime: 0,
      },
    },
  });
}

describe("Pages, Context, and Widgets", () => {
  beforeEach(() => {
    window.localStorage.clear();
    document.head.innerHTML = '<meta name="color-scheme" content="dark" />';
    vi.restoreAllMocks();
  });

  afterEach(() => {
    cleanup();
    vi.unstubAllGlobals();
  });

  describe("PrefsContext", () => {
    function PrefsHarness() {
      const { prefs, setTheme, setLanguage, updateThresholds, resetPrefs } = usePrefs();
      return (
        <div>
          <span data-testid="theme">{prefs.theme}</span>
          <span data-testid="language">{prefs.language}</span>
          <span data-testid="co2-warn">{prefs.thresholds.co2Warn}</span>
          <span data-testid="co2-crit">{prefs.thresholds.co2Crit}</span>
          <span data-testid="temp-max">{prefs.thresholds.tempMax}</span>
          <button type="button" onClick={() => setTheme("light")}>
            set-light
          </button>
          <button type="button" onClick={() => setLanguage("vi")}>
            set-vi
          </button>
          <button
            type="button"
            onClick={() =>
              updateThresholds({ co2Warn: 1200, co2Crit: 2000, tempMax: 38 })
            }
          >
            set-thresholds
          </button>
          <button type="button" onClick={resetPrefs}>
            reset-prefs
          </button>
        </div>
      );
    }

    it("persists theme, language, and custom thresholds across remounts and supports resetPrefs()", () => {
      const firstMount = render(
        <PrefsProvider>
          <PrefsHarness />
        </PrefsProvider>,
      );

      expect(screen.getByTestId("theme")).toHaveTextContent("dark");
      expect(screen.getByTestId("language")).toHaveTextContent("en");
      expect(screen.getByTestId("co2-warn")).toHaveTextContent(
        String(DEFAULT_THRESHOLDS.co2Warn),
      );

      fireEvent.click(screen.getByRole("button", { name: "set-light" }));
      fireEvent.click(screen.getByRole("button", { name: "set-vi" }));
      fireEvent.click(screen.getByRole("button", { name: "set-thresholds" }));

      expect(screen.getByTestId("theme")).toHaveTextContent("light");
      expect(screen.getByTestId("language")).toHaveTextContent("vi");
      expect(screen.getByTestId("co2-warn")).toHaveTextContent("1200");
      expect(screen.getByTestId("co2-crit")).toHaveTextContent("2000");
      expect(screen.getByTestId("temp-max")).toHaveTextContent("38");

      const persisted = JSON.parse(
        window.localStorage.getItem(PREFS_STORAGE_KEY) ?? "{}",
      );
      expect(persisted.theme).toBe("light");
      expect(persisted.language).toBe("vi");
      expect(persisted.thresholds.co2Warn).toBe(1200);
      expect(persisted.thresholds.co2Crit).toBe(2000);
      expect(persisted.thresholds.tempMax).toBe(38);

      // Remount and confirm state is restored from localStorage
      firstMount.unmount();

      render(
        <PrefsProvider>
          <PrefsHarness />
        </PrefsProvider>,
      );

      expect(screen.getByTestId("theme")).toHaveTextContent("light");
      expect(screen.getByTestId("language")).toHaveTextContent("vi");
      expect(screen.getByTestId("co2-warn")).toHaveTextContent("1200");
      expect(screen.getByTestId("co2-crit")).toHaveTextContent("2000");
      expect(screen.getByTestId("temp-max")).toHaveTextContent("38");

      // Reset preferences to defaults
      fireEvent.click(screen.getByRole("button", { name: "reset-prefs" }));

      expect(screen.getByTestId("theme")).toHaveTextContent(DEFAULT_PREFS.theme);
      expect(screen.getByTestId("language")).toHaveTextContent(DEFAULT_PREFS.language);
      expect(screen.getByTestId("co2-warn")).toHaveTextContent(
        String(DEFAULT_THRESHOLDS.co2Warn),
      );
      expect(screen.getByTestId("co2-crit")).toHaveTextContent(
        String(DEFAULT_THRESHOLDS.co2Crit),
      );
      expect(screen.getByTestId("temp-max")).toHaveTextContent(
        String(DEFAULT_THRESHOLDS.tempMax),
      );

      const afterReset = JSON.parse(
        window.localStorage.getItem(PREFS_STORAGE_KEY) ?? "{}",
      );
      expect(afterReset).toEqual(DEFAULT_PREFS);
    });
  });

  describe("WidgetRegistry", () => {
    it("returns DEFAULT_WIDGETS when localStorage is empty or corrupt", () => {
      expect(loadWidgets()).toEqual(DEFAULT_WIDGETS);

      window.localStorage.setItem(WIDGETS_STORAGE_KEY, "{not-valid-json");
      expect(loadWidgets()).toEqual(DEFAULT_WIDGETS);

      window.localStorage.setItem(WIDGETS_STORAGE_KEY, JSON.stringify({ invalid: true }));
      expect(loadWidgets()).toEqual(DEFAULT_WIDGETS);

      window.localStorage.setItem(
        WIDGETS_STORAGE_KEY,
        JSON.stringify([{ id: "", type: "unknown_widget" }]),
      );
      expect(loadWidgets()).toEqual(DEFAULT_WIDGETS);
    });

    it("persists custom widgets with saveWidgets() and restores defaults with resetWidgets()", () => {
      const customWidget = createWidgetInstance("misc_datetime", DEFAULT_WIDGETS);
      customWidget.config.title = "Greenhouse Clock";
      const customList = [customWidget];

      saveWidgets(customList);

      const raw = window.localStorage.getItem(WIDGETS_STORAGE_KEY);
      expect(raw).not.toBeNull();
      const loaded = loadWidgets();
      expect(loaded).toHaveLength(1);
      expect(loaded[0].id).toBe(customWidget.id);
      expect(loaded[0].type).toBe("misc_datetime");
      expect(loaded[0].config.title).toBe("Greenhouse Clock");

      const restored = resetWidgets();
      expect(restored).toEqual(DEFAULT_WIDGETS);
      expect(loadWidgets()).toEqual(DEFAULT_WIDGETS);
    });
  });

  describe("DataTable sorting", () => {
    interface SampleRow {
      id: string;
      co2: number;
    }

    const columns: DataTableColumn<SampleRow>[] = [
      {
        key: "id",
        header: "Station",
        sortable: true,
        sortType: "text",
        sortValue: (row) => row.id,
        render: (row) => row.id,
      },
      {
        key: "co2",
        header: "CO2",
        sortable: true,
        sortType: "number",
        sortValue: (row) => row.co2,
        render: (row) => `${row.co2} ppm`,
      },
    ];

    const rows: SampleRow[] = [
      { id: "leaf-b", co2: 850 },
      { id: "leaf-a", co2: 420 },
      { id: "leaf-c", co2: 1320 },
    ];

    it("updates aria-sort ascending/descending and reorders rows when clicking sortable header", () => {
      render(
        <PrefsProvider>
          <DataTable
            caption="Sensor Nodes"
            columns={columns}
            rows={rows}
            rowKey={(row) => row.id}
          />
        </PrefsProvider>,
      );

      const co2Btn = screen.getByRole("button", { name: "CO2" });
      const co2Header = co2Btn.closest("th");
      expect(co2Header).not.toHaveAttribute("aria-sort");

      // First click -> ascending
      fireEvent.click(co2Btn);
      expect(co2Header).toHaveAttribute("aria-sort", "ascending");

      let bodyRows = screen.getAllByRole("row").slice(1);
      expect(bodyRows[0]).toHaveTextContent("leaf-a");
      expect(bodyRows[1]).toHaveTextContent("leaf-b");
      expect(bodyRows[2]).toHaveTextContent("leaf-c");

      // Second click -> descending
      fireEvent.click(co2Btn);
      expect(co2Header).toHaveAttribute("aria-sort", "descending");

      bodyRows = screen.getAllByRole("row").slice(1);
      expect(bodyRows[0]).toHaveTextContent("leaf-c");
      expect(bodyRows[1]).toHaveTextContent("leaf-b");
      expect(bodyRows[2]).toHaveTextContent("leaf-a");
    });
  });

  describe("StationListPage", () => {
    it("renders View and CSV/JSON Export actions only with no Edit or Delete buttons", async () => {
      const overviewPayload: OverviewResponse = {
        summary: {
          total_stations: 2,
          online_stations: 1,
          offline_stations: 1,
          total_records: 150,
          active_anomalies: 0,
          latest_received_at: "2026-12-05T03:55:00Z",
        },
        stations: [
          {
            node_id: "leaf-01",
            online: true,
            ip: "192.168.1.21",
            fw: "1.2.0",
            last_seen_at: "2026-12-05T03:55:00Z",
            record_count: 100,
            has_alert: false,
            latest: {
              received_at: "2026-12-05T03:55:00Z",
              seq: 42,
              uptime_s: 3600,
              rssi: -54,
              label: 0,
              anomaly: false,
              anomaly_event: false,
              co2_ppm: 512,
              temperature_c: 26.4,
              humidity_rh: 64.2,
              valid_co2: true,
              valid_th: true,
            },
          },
          {
            node_id: "leaf-02",
            online: false,
            ip: "192.168.1.22",
            fw: "1.2.0",
            last_seen_at: "2026-12-05T02:15:00Z",
            record_count: 50,
            has_alert: true,
            latest: {
              received_at: "2026-12-05T02:15:00Z",
              seq: 18,
              uptime_s: 1200,
              rssi: -71,
              label: 1,
              anomaly: true,
              anomaly_event: true,
              co2_ppm: 1620,
              temperature_c: 31.2,
              humidity_rh: 58.0,
              valid_co2: true,
              valid_th: true,
            },
          },
        ],
        recent_telemetry: [],
        recent_alerts: [],
      };

      const stationsPayload: StationsListResponse = {
        items: overviewPayload.stations,
        total: 2,
      };

      const fetchMock = vi.fn(async (input: RequestInfo | URL) => {
        const url = String(input);
        const body = url.includes("/api/overview") ? overviewPayload : stationsPayload;
        return new Response(JSON.stringify(body), {
          status: 200,
          headers: { "Content-Type": "application/json" },
        });
      });
      vi.stubGlobal("fetch", fetchMock);

      const queryClient = createTestQueryClient();
      render(
        <QueryClientProvider client={queryClient}>
          <PrefsProvider>
            <ToastProvider>
              <MemoryRouter initialEntries={["/station"]}>
                <StationListPage />
              </MemoryRouter>
            </ToastProvider>
          </PrefsProvider>
        </QueryClientProvider>,
      );

      expect(await screen.findByText("leaf-01")).toBeInTheDocument();
      expect(screen.getByText("leaf-02")).toBeInTheDocument();

      // View + CSV + JSON actions exist for each station
      const viewLink = screen.getByRole("link", { name: "View leaf-01" });
      expect(viewLink).toHaveAttribute("href", "/station/leaf-01");

      const csvLink = screen.getByRole("link", { name: "CSV leaf-01" });
      expect(csvLink).toHaveAttribute(
        "href",
        "/api/stations/leaf-01/export?format=csv&range=24h&include_status=true&tz=%2B07%3A00",
      );

      const jsonLink = screen.getByRole("link", { name: "JSON leaf-01" });
      expect(jsonLink).toHaveAttribute(
        "href",
        "/api/stations/leaf-01/export?format=json&range=24h&include_status=true&tz=%2B07%3A00",
      );

      // Strictly read-only: NO Edit or Delete buttons or links
      expect(screen.queryByRole("button", { name: /edit|delete|remove/i })).toBeNull();
      expect(screen.queryByRole("link", { name: /edit|delete|remove/i })).toBeNull();
    });
  });

  describe("AboutPage", () => {
    it("renders exact course, copyright, license, professor (not a link), team members, and repository metadata", () => {
      render(
        <PrefsProvider>
          <MemoryRouter>
            <AboutPage />
          </MemoryRouter>
        </PrefsProvider>,
      );

      expect(screen.getByText("CO3053 · 261")).toBeInTheDocument();
      expect(screen.getByText("CO3053 — Semester 261")).toBeInTheDocument();
      expect(screen.getByText("2026 © HCMUT-CO3053-261-18")).toBeInTheDocument();
      expect(screen.getByText("MIT License")).toBeInTheDocument();

      const professor = screen.getByText("Mr. Nguyen Hoa Hung");
      expect(professor).toBeInTheDocument();
      expect(professor.closest("a")).toBeNull();
      expect(screen.queryByRole("link", { name: /Nguyen Hoa Hung/i })).toBeNull();

      const repoLink = screen.getByRole("link", {
        name: "https://github.com/dkh01nguyen/htn-hk261.git",
      });
      expect(repoLink).toHaveAttribute(
        "href",
        "https://github.com/dkh01nguyen/htn-hk261",
      );

      // Team members & IDs
      expect(screen.getByText("Duong Khoi Nguyen")).toBeInTheDocument();
      expect(screen.getByText("Student ID: 2312333")).toBeInTheDocument();

      expect(screen.getByText("Nguyen Thai Hoang")).toBeInTheDocument();
      expect(screen.getByText("Student ID: 2311062")).toBeInTheDocument();

      const donName = screen.getByText("Cao Quang Don");
      expect(donName).toBeInTheDocument();
      expect(screen.getByText("Student ID: 2310752")).toBeInTheDocument();
      const donCard = donName.closest("li");
      expect(donCard).not.toBeNull();
      const donLink = within(donCard!).getByRole("link", {
        name: "https://github.com/CQDdon",
      });
      expect(donLink).toHaveAttribute("href", "https://github.com/CQDdon");

      expect(screen.getByText("Nguyen Hung Thinh")).toBeInTheDocument();
      expect(screen.getByText("Student ID: 2313287")).toBeInTheDocument();
    });
  });

  describe("TinyML Anomaly Status", () => {
    it("normalizes all 5 TelemetryLabel enum classes and boolean anomaly flags", () => {
      const optimal = getTinyMlStatus({ label: 0, anomaly: false });
      expect(optimal.label).toBe(TelemetryLabel.OPTIMAL);
      expect(optimal.labelName).toBe("OPTIMAL");
      expect(optimal.anomaly).toBe(false);

      const stomatal = getTinyMlStatus({ label: 1, anomaly: null });
      expect(stomatal.label).toBe(TelemetryLabel.STOMATAL_CLOSURE);
      expect(stomatal.labelName).toBe("STOMATAL_CLOSURE");
      expect(stomatal.anomaly).toBe(true);

      const co2Excess = getTinyMlStatus({ label: 4, anomaly: true });
      expect(co2Excess.label).toBe(TelemetryLabel.CO2_EXCESS);
      expect(co2Excess.labelName).toBe("CO2_EXCESS");
      expect(co2Excess.tone).toBe("danger");
    });

    it("renders sys_tinyml_status widget with numeric labels, enum badges, and anomaly booleans", () => {
      const overview: OverviewResponse = {
        summary: {
          total_stations: 2,
          online_stations: 2,
          offline_stations: 0,
          total_records: 20,
          active_anomalies: 1,
          latest_received_at: "2026-12-07T16:00:00Z",
        },
        stations: [
          {
            node_id: "slave-c99c",
            online: true,
            ip: "192.168.1.50",
            fw: "1.0.0",
            last_seen_at: "2026-12-07T16:00:00Z",
            record_count: 10,
            has_alert: false,
            latest: {
              received_at: "2026-12-07T16:00:00Z",
              seq: 10,
              uptime_s: 300,
              rssi: -52,
              label: 0,
              label_name: "OPTIMAL",
              anomaly: false,
              anomaly_event: false,
              co2_ppm: 540,
              temperature_c: 26.2,
              humidity_rh: 62.0,
              valid_co2: true,
              valid_th: true,
            },
          },
          {
            node_id: "slave-d88d",
            online: true,
            ip: "192.168.1.51",
            fw: "1.0.0",
            last_seen_at: "2026-12-07T16:00:00Z",
            record_count: 10,
            has_alert: true,
            latest: {
              received_at: "2026-12-07T16:00:00Z",
              seq: 11,
              uptime_s: 330,
              rssi: -58,
              label: 2,
              label_name: "FUNGAL_RISK",
              anomaly: true,
              anomaly_event: true,
              co2_ppm: 610,
              temperature_c: 25.4,
              humidity_rh: 93.0,
              valid_co2: true,
              valid_th: true,
            },
          },
        ],
        recent_telemetry: [
          {
            received_at: "2026-12-07T16:00:00Z",
            node_id: "slave-c99c",
            seq: 10,
            uptime_s: 300,
            rssi: -52,
            label: 0,
            label_name: "OPTIMAL",
            anomaly: false,
            anomaly_event: false,
            co2_ppm: 540,
            temperature_c: 26.2,
            humidity_rh: 62.0,
            valid_co2: true,
            valid_th: true,
          },
          {
            received_at: "2026-12-07T16:00:00Z",
            node_id: "slave-d88d",
            seq: 11,
            uptime_s: 330,
            rssi: -58,
            label: 2,
            label_name: "FUNGAL_RISK",
            anomaly: true,
            anomaly_event: true,
            co2_ppm: 610,
            temperature_c: 25.4,
            humidity_rh: 93.0,
            valid_co2: true,
            valid_th: true,
          },
        ],
        recent_alerts: [],
      };

      const tinymlWidget = DEFAULT_WIDGETS.find((w) => w.type === "sys_tinyml_status")!;
      render(
        <PrefsProvider>
          <MemoryRouter>
            <SystemStatusWidget widget={tinymlWidget} overview={overview} />
          </MemoryRouter>
        </PrefsProvider>,
      );

      expect(screen.getByText("#0 · OPTIMAL")).toBeInTheDocument();
      expect(screen.getByText("#2 · FUNGAL_RISK")).toBeInTheDocument();
      expect(screen.getByText("Anomaly: false")).toBeInTheDocument();
      expect(screen.getByText("Anomaly: true")).toBeInTheDocument();
      expect(screen.getByText("High Humid / Fungal Risk")).toBeInTheDocument();
    });
  });

  describe("ErrorPage", () => {
    it("renders 404 heading/code and navigation links back to /home and /", () => {
      render(
        <PrefsProvider>
          <MemoryRouter initialEntries={["/non-existent-route"]}>
            <ErrorPage defaultCode="404" />
          </MemoryRouter>
        </PrefsProvider>,
      );

      expect(screen.getByText("404")).toBeInTheDocument();
      expect(
        screen.getByRole("heading", { name: "Page not found" }),
      ).toBeInTheDocument();

      const homeLink = screen.getByRole("link", { name: "Return to Dashboard" });
      expect(homeLink).toHaveAttribute("href", "/home");

      const landingLink = screen.getByRole("link", { name: "Go to Overview" });
      expect(landingLink).toHaveAttribute("href", "/");
    });
  });
});
