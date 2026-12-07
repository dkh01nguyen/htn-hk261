# Changelog

All notable changes to the `miotGarden` web dashboard (`web/`) are documented in this file.

## [1.1.0] - 2026-12-07

### Added
- **TinyML 5-Class Anomaly Detection Integration (`OPTIMAL`..`CO2_EXCESS`):**
  - Standardized `TelemetryLabel` (`0: OPTIMAL`, `1: STOMATAL_CLOSURE`, `2: FUNGAL_RISK`, `3: CO2_STARVATION`, `4: CO2_EXCESS`) and boolean `anomaly` handling across `web/backend/queries.py` (integer `label`, `label_name`, boolean `anomaly`, `label_name` CSV export column, and category details in `/api/alerts`).
  - Added the `sys_tinyml_status` TinyML Anomaly Detection widget on `/home` showing per-station labels, `anomaly: true/false` status, and recent 5-class sample distribution.
  - Added sortable `TinyML` classification column on `/station`, dedicated TinyML Anomaly Classification card on `/station/:id`, and localized category alert titles across the Alert Feed and Notification modal.

### Changed
- **About & Footer Attribution:** Updated copyright symbol to `2026 © HCMUT-CO3053-261-18` and added Cao Quang Don's GitHub link (`https://github.com/CQDdon`) on `/about`.

## [1.0.0] - 2026-12-05

### Added
- **Read-Only FastAPI + SQLite WAL Backend (`web/backend/`):**
  - Implemented `db.py` enforcing `PRAGMA query_only = ON` (`timeout=30`, `row_factory=sqlite3.Row`) with graceful fallback when the SQLite database file or `telemetry` / `status` tables are missing.
  - Added read-only REST endpoints (`GET /api/health`, `/api/overview`, `/api/stations`, `/api/stations/{node_id}`, `/api/stations/{node_id}/telemetry`, `/api/stations/{node_id}/status`, `/api/stations/{node_id}/export`, `/api/alerts`) plus SPA static asset and `index.html` fallback serving.
  - Added CSV and JSON telemetry/status export with configurable time range, status-event inclusion, and timezone offset formatting.
- **Monotone-Green Glassmorphism Design System (`web/frontend/`):**
  - Built Zen-inspired translucent glass card tokens, responsive layout shell (`AppShell`), semantic status accents, Dark/Light/Auto themes using CSS `light-dark()`, and early `theme-init.js` initialization to prevent theme flash.
  - Implemented accessible shared primitives including native `<dialog>` `Modal`, toast notifications, and responsive `@container` sortable `DataTable` (`<th scope="col"><button>` with `aria-sort`).
- **Bilingual EN/VI i18n & Local-First Preferences:**
  - Added full English (default) and Vietnamese translation coverage (`translations.json`) and `PrefsContext` persisting theme, language, polling interval, chart options, and custom CO₂ / temperature / humidity alert thresholds in `localStorage` (`miotgarden_prefs_v1`).
- **Customizable Widget Dashboard (`/home`):**
  - Implemented `react-grid-layout` drag-and-resize widget grid with Apache ECharts time-series visualizations, KPI cards, station directory widget, live alert feed, local clock, and `WidgetRegistry` persistence (`miotgarden_widgets_v1`) with add/configure/reset controls.
- **Station Directory, Detail & Export (`/station`, `/station/:id`):**
  - Built read-only station directory with live search, status filters (`all`, `online`, `offline`, `alert`), sorting, and View + CSV/JSON Export actions only (no edit or delete mutations).
  - Built station detail view featuring interactive CO₂, temperature, humidity, and RSSI history charts, 24-hour min/avg/max statistics, connectivity/LWT status history, and parameterized export controls.
- **Landing, Settings, About, Help & Error Pages (`/`, `/settings`, `/about`, `/help`, `/errors`):**
  - Added Landing overview (`/`), browser-local Preferences (`/settings`), Help & FAQs (`/help`), friendly Error/404/500/503 view (`/errors` and wildcard `*`), and About page (`/about`) with HCMUT `CO3053` semester `261` attribution, `2026 (c) HCMUT-CO3053-261-18`, MIT License, professor, team members, and repository link.
- **Containerization & Automated Test Suites:**
  - Created multi-stage `web/Dockerfile` (`node:22-alpine` frontend build + `python:3.12-slim` FastAPI runtime).
  - Added backend `pytest` integration suite (`web/backend/tests/test_api.py`) and frontend Vitest + React Testing Library suites (`foundation.test.tsx`, `pages_and_widgets.test.tsx`).
