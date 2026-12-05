import { useMemo, useState } from "react";
import { Plus } from "@phosphor-icons/react";
import { usePrefs } from "../../context/PrefsContext";
import { Modal } from "../ui/Modal";
import {
  WIDGET_CATALOG,
  type WidgetCategory,
  type WidgetType,
} from "./WidgetRegistry";

export interface WidgetLibraryModalProps {
  open: boolean;
  onClose: () => void;
  onAddWidget: (type: WidgetType) => void;
}

type CategoryFilter = "all" | WidgetCategory;

const CATEGORIES: { key: CategoryFilter; en: string; vi: string }[] = [
  { key: "all", en: "All", vi: "Tất cả" },
  { key: "telemetry", en: "Telemetry", vi: "Cảm biến" },
  { key: "system", en: "System", vi: "Hệ thống" },
  { key: "actions", en: "Actions", vi: "Thao tác" },
  { key: "misc", en: "Misc", vi: "Tiện ích" },
];

export function WidgetLibraryModal({
  open,
  onClose,
  onAddWidget,
}: WidgetLibraryModalProps) {
  const { prefs, t } = usePrefs();
  const isVi = prefs.language === "vi";
  const [category, setCategory] = useState<CategoryFilter>("all");

  const filteredItems = useMemo(() => {
    if (category === "all") return WIDGET_CATALOG;
    return WIDGET_CATALOG.filter((item) => item.category === category);
  }, [category]);

  return (
    <Modal
      open={open}
      onClose={onClose}
      title={isVi ? "Thư viện tiện ích" : "Widget Library"}
      wide
      footer={
        <button type="button" className="btn" onClick={onClose}>
          {t("common.close")}
        </button>
      }
    >
      <div style={{ display: "grid", gap: "1rem" }}>
        <div
          role="group"
          aria-label={isVi ? "Lọc theo danh mục" : "Filter by category"}
          style={{ display: "flex", flexWrap: "wrap", gap: "0.45rem" }}
        >
          {CATEGORIES.map((cat) => {
            const active = category === cat.key;
            return (
              <button
                key={cat.key}
                type="button"
                className={active ? "btn btn--primary btn--sm" : "btn btn--sm"}
                aria-pressed={active}
                onClick={() => setCategory(cat.key)}
              >
                {isVi ? cat.vi : cat.en}
              </button>
            );
          })}
        </div>

        <ul
          style={{
            listStyle: "none",
            margin: 0,
            padding: 0,
            display: "grid",
            gridTemplateColumns: "repeat(auto-fill, minmax(240px, 1fr))",
            gap: "0.75rem",
          }}
        >
          {filteredItems.map((item) => {
            const catMeta = CATEGORIES.find((c) => c.key === item.category);
            const title = isVi ? item.titleVi : item.titleEn;
            const desc = isVi ? item.descVi : item.descEn;
            return (
              <li
                key={item.type}
                style={{
                  display: "flex",
                  flexDirection: "column",
                  justifyContent: "space-between",
                  gap: "0.7rem",
                  padding: "0.85rem 0.95rem",
                  borderRadius: "var(--radius-md)",
                  border: "1px solid var(--border-glass)",
                  background: "var(--surface-subtle)",
                }}
              >
                <div style={{ display: "grid", gap: "0.35rem" }}>
                  <div style={{ display: "flex", alignItems: "center", justifyContent: "space-between", gap: "0.4rem" }}>
                    <strong style={{ fontSize: "0.92rem" }}>{title}</strong>
                    <span className="badge badge--neutral tabular">
                      {item.defaultW}×{item.defaultH}
                    </span>
                  </div>
                  <p style={{ margin: 0, fontSize: "0.82rem", color: "var(--text-secondary)" }}>
                    {desc}
                  </p>
                </div>

                <div style={{ display: "flex", alignItems: "center", justifyContent: "space-between", gap: "0.5rem" }}>
                  <span className="badge badge--info">
                    {catMeta ? (isVi ? catMeta.vi : catMeta.en) : item.category}
                  </span>
                  <button
                    type="button"
                    className="btn btn--primary btn--sm"
                    onClick={() => onAddWidget(item.type)}
                    aria-label={`${isVi ? "Thêm" : "Add"} ${title}`}
                  >
                    <Plus size={14} weight="bold" aria-hidden="true" />
                    <span>{isVi ? "Thêm" : "Add"}</span>
                  </button>
                </div>
              </li>
            );
          })}
        </ul>
      </div>
    </Modal>
  );
}
