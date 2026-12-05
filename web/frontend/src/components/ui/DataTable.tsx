import { useId, useMemo, useState, type ReactNode } from "react";
import { CaretUp } from "@phosphor-icons/react";
import { usePrefs } from "../../context/PrefsContext";

export type ColumnSortType = "text" | "number" | "date";
export type AriaSortDirection = "ascending" | "descending";

export interface DataTableColumn<T> {
  key: string;
  header: string;
  sortable?: boolean;
  sortType?: ColumnSortType;
  sortValue?: (row: T) => string | number | Date | null | undefined;
  render: (row: T) => ReactNode;
  align?: "start" | "end";
}

export interface DataTableProps<T> {
  caption: string;
  columns: DataTableColumn<T>[];
  rows: T[];
  rowKey: (row: T, index: number) => string;
  initialSortKey?: string;
  initialSortDir?: AriaSortDirection;
  pageSize?: number;
  emptyMessage?: string;
}

const textCollator = new Intl.Collator(undefined, {
  numeric: true,
  sensitivity: "base",
});

function toComparableNumber(
  raw: string | number | Date | null | undefined,
  sortType: ColumnSortType,
): number | null {
  if (raw === null || raw === undefined || raw === "") {
    return null;
  }
  if (raw instanceof Date) {
    const ms = raw.getTime();
    return Number.isNaN(ms) ? null : ms;
  }
  if (typeof raw === "number") {
    return Number.isFinite(raw) ? raw : null;
  }
  if (sortType === "date") {
    const ms = Date.parse(raw);
    return Number.isNaN(ms) ? null : ms;
  }
  const num = Number(raw);
  return Number.isFinite(num) ? num : null;
}

export function DataTable<T>({
  caption,
  columns,
  rows,
  rowKey,
  initialSortKey,
  initialSortDir = "ascending",
  pageSize = 15,
  emptyMessage,
}: DataTableProps<T>) {
  const { t } = usePrefs();
  const captionId = useId();
  const [sortKey, setSortKey] = useState<string | null>(initialSortKey ?? null);
  const [sortDir, setSortDir] = useState<AriaSortDirection>(initialSortDir);
  const [page, setPage] = useState(1);
  const [sortAnnouncement, setSortAnnouncement] = useState("");

  const activeCol = useMemo(
    () => columns.find((col) => col.key === sortKey && col.sortable),
    [columns, sortKey],
  );

  const sortedRows = useMemo(() => {
    if (!activeCol) return rows;
    const factor = sortDir === "ascending" ? 1 : -1;
    const sortType: ColumnSortType = activeCol.sortType ?? "text";
    const getVal = activeCol.sortValue;
    if (!getVal) return rows;

    return [...rows].sort((a, b) => {
      const rawA = getVal(a);
      const rawB = getVal(b);

      if (sortType === "number" || sortType === "date") {
        const numA = toComparableNumber(rawA, sortType);
        const numB = toComparableNumber(rawB, sortType);
        if (numA === null && numB === null) return 0;
        if (numA === null) return 1;
        if (numB === null) return -1;
        return factor * (numA - numB);
      }

      const strA = rawA === null || rawA === undefined ? "" : String(rawA);
      const strB = rawB === null || rawB === undefined ? "" : String(rawB);
      if (!strA && !strB) return 0;
      if (!strA) return 1;
      if (!strB) return -1;
      return factor * textCollator.compare(strA, strB);
    });
  }, [rows, activeCol, sortDir]);

  const totalPages = Math.max(1, Math.ceil(sortedRows.length / pageSize));
  const safePage = Math.min(page, totalPages);

  const pagedRows = useMemo(() => {
    if (pageSize <= 0) return sortedRows;
    const start = (safePage - 1) * pageSize;
    return sortedRows.slice(start, start + pageSize);
  }, [sortedRows, safePage, pageSize]);

  const handleSort = (column: DataTableColumn<T>) => {
    if (!column.sortable) return;
    const nextDir: AriaSortDirection =
      sortKey === column.key && sortDir === "ascending"
        ? "descending"
        : "ascending";
    setSortKey(column.key);
    setSortDir(nextDir);
    setPage(1);
    setSortAnnouncement(
      t("table.sortedStatus", {
        column: column.header,
        direction: t(`table.${nextDir}`),
        count: rows.length,
      }),
    );
  };

  return (
    <div className="data-table-shell">
      <div role="status" className="visually-hidden">
        {sortAnnouncement}
      </div>

      <div
        tabIndex={0}
        role="region"
        aria-labelledby={captionId}
        className="table-wrapper"
      >
        <table className="data-table">
          <caption id={captionId}>{caption}</caption>
          <thead>
            <tr>
              {columns.map((col) => {
                const isSorted = Boolean(col.sortable && sortKey === col.key);
                return (
                  <th
                    key={col.key}
                    scope="col"
                    data-type={col.sortType ?? "text"}
                    aria-sort={isSorted ? sortDir : undefined}
                    style={col.align === "end" ? { textAlign: "end" } : undefined}
                  >
                    {col.sortable ? (
                      <button
                        type="button"
                        aria-description={t("table.sortable")}
                        onClick={() => handleSort(col)}
                      >
                        <span>{col.header}</span>
                        <span className="data-table__sort-icon" aria-hidden="true">
                          <CaretUp size={14} weight="bold" />
                        </span>
                      </button>
                    ) : (
                      col.header
                    )}
                  </th>
                );
              })}
            </tr>
          </thead>
          <tbody>
            {pagedRows.length === 0 ? (
              <tr>
                <td colSpan={columns.length} className="data-table__empty">
                  {emptyMessage ?? t("table.empty")}
                </td>
              </tr>
            ) : (
              pagedRows.map((row, idx) => (
                <tr key={rowKey(row, (safePage - 1) * pageSize + idx)}>
                  {columns.map((col) => (
                    <td
                      key={col.key}
                      data-label={col.header}
                      style={col.align === "end" ? { textAlign: "end" } : undefined}
                    >
                      {col.render(row)}
                    </td>
                  ))}
                </tr>
              ))
            )}
          </tbody>
        </table>
      </div>

      {sortedRows.length > pageSize && pageSize > 0 ? (
        <div className="table-pagination">
          <span className="tabular">
            {t("table.rowsCount", { count: sortedRows.length })}
          </span>
          <div className="table-pagination__controls">
            <button
              type="button"
              className="btn btn--sm"
              disabled={safePage <= 1}
              onClick={() => setPage((p) => Math.max(1, p - 1))}
            >
              {t("table.prev")}
            </button>
            <span className="tabular">
              {t("table.pageOf", { page: safePage, total: totalPages })}
            </span>
            <button
              type="button"
              className="btn btn--sm"
              disabled={safePage >= totalPages}
              onClick={() => setPage((p) => Math.min(totalPages, p + 1))}
            >
              {t("table.next")}
            </button>
          </div>
        </div>
      ) : null}
    </div>
  );
}
