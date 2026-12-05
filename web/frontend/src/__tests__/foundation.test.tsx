import { render, screen, fireEvent } from "@testing-library/react";
import { describe, expect, it, vi, beforeEach } from "vitest";
import { buildStationExportUrl } from "../api/client";
import { PrefsProvider, PREFS_STORAGE_KEY, usePrefs } from "../context/PrefsContext";
import { Modal } from "../components/ui/Modal";
import { DataTable, type DataTableColumn } from "../components/ui/DataTable";

describe("Phase 2 Foundation", () => {
  beforeEach(() => {
    window.localStorage.clear();
    document.head.innerHTML = '<meta name="color-scheme" content="dark" />';
  });

  it("builds station export URL with encoded nodeId and query params", () => {
    const url = buildStationExportUrl("node/01", {
      format: "json",
      range: "7d",
      include_status: false,
      tz: "+07:00",
    });
    expect(url).toBe(
      "/api/stations/node%2F01/export?format=json&range=7d&include_status=false&tz=%2B07%3A00",
    );
  });

  it("persists theme and language preferences under miotgarden_prefs_v1", () => {
    function Harness() {
      const { prefs, toggleTheme, toggleLanguage, t } = usePrefs();
      return (
        <div>
          <span data-testid="theme">{prefs.theme}</span>
          <span data-testid="lang">{prefs.language}</span>
          <span data-testid="title">{t("nav.home")}</span>
          <button type="button" onClick={toggleTheme}>
            theme
          </button>
          <button type="button" onClick={toggleLanguage}>
            lang
          </button>
        </div>
      );
    }

    render(
      <PrefsProvider>
        <Harness />
      </PrefsProvider>,
    );

    expect(screen.getByTestId("theme")).toHaveTextContent("dark");
    expect(screen.getByTestId("lang")).toHaveTextContent("en");
    expect(screen.getByTestId("title")).toHaveTextContent("Dashboard");

    fireEvent.click(screen.getByText("theme"));
    fireEvent.click(screen.getByText("lang"));

    expect(screen.getByTestId("theme")).toHaveTextContent("light");
    expect(screen.getByTestId("lang")).toHaveTextContent("vi");
    expect(screen.getByTestId("title")).toHaveTextContent("Bảng điều khiển");
    expect(document.documentElement.dataset.theme).toBe("light");
    expect(
      document.querySelector<HTMLMetaElement>('meta[name="color-scheme"]')?.content,
    ).toBe("light");
    const saved = JSON.parse(window.localStorage.getItem(PREFS_STORAGE_KEY) ?? "{}");
    expect(saved.theme).toBe("light");
    expect(saved.language).toBe("vi");
  });

  it("renders native <dialog> Modal without redundant role or aria-modal", () => {
    const onClose = vi.fn();
    render(
      <PrefsProvider>
        <Modal open={true} onClose={onClose} title="Test Dialog">
          <p>Dialog content</p>
        </Modal>
      </PrefsProvider>,
    );

    const dialog = document.querySelector("dialog");
    expect(dialog).not.toBeNull();
    expect(dialog).toHaveAttribute("open");
    expect(dialog).not.toHaveAttribute("role");
    expect(dialog).not.toHaveAttribute("aria-modal");
    expect(dialog?.getAttribute("aria-labelledby")).toBeTruthy();

    fireEvent.click(screen.getByRole("button", { name: "Close" }));
    expect(onClose).toHaveBeenCalled();
  });

  it("renders semantic sortable DataTable with aria-sort on active column only", () => {
    interface Row {
      id: string;
      co2: number;
    }
    const columns: DataTableColumn<Row>[] = [
      {
        key: "id",
        header: "Node",
        sortable: true,
        sortType: "text",
        sortValue: (r) => r.id,
        render: (r) => r.id,
      },
      {
        key: "co2",
        header: "CO2",
        sortable: true,
        sortType: "number",
        sortValue: (r) => r.co2,
        render: (r) => String(r.co2),
      },
    ];
    const rows: Row[] = [
      { id: "node-2", co2: 900 },
      { id: "node-10", co2: 450 },
    ];

    render(
      <PrefsProvider>
        <DataTable
          caption="Stations"
          columns={columns}
          rows={rows}
          rowKey={(r) => r.id}
        />
      </PrefsProvider>,
    );

    const region = screen.getByRole("region", { name: "Stations" });
    expect(region).toHaveAttribute("tabindex", "0");

    const co2Btn = screen.getByRole("button", { name: "CO2" });
    fireEvent.click(co2Btn);
    expect(co2Btn.closest("th")).toHaveAttribute("aria-sort", "ascending");
    expect(screen.getByRole("button", { name: "Node" }).closest("th")).not.toHaveAttribute(
      "aria-sort",
    );

    const cells = screen.getAllByRole("cell");
    expect(cells[0]).toHaveTextContent("node-10");
    expect(cells[2]).toHaveTextContent("node-2");
  });
});
