# miotGarden Web Dashboard

Public, read-only web dashboard for monitoring greenhouse environmental telemetry across `miotGarden` ESP32-S3 sensor nodes.

- **Production URL:** https://miotgarden.hungthinhcloud.freeddns.org
- **Course / Group:** HCMUT `CO3053` (Semester `261`) — `2026 (c) HCMUT-CO3053-261-18`
- **License:** MIT License

## Overview & Features

`miotGarden` presents live and historical CO₂, temperature, humidity, Wi-Fi RSSI, and sensor anomaly metrics collected over MQTT into a SQLite WAL database.

- **Public Read-Only Portal:** Zero authentication required; backend connections enforce `PRAGMA query_only = ON`, and station directories permit **View** and **Export (CSV/JSON)** actions only (no edit or delete mutations).
- **Monotone Green Glassmorphism UI:** Zen-inspired translucent glass cards with Dark, Light, and Auto (system) themes initialized via `theme-init.js` and CSS `light-dark()`.
- **Bilingual (EN / VI):** Full English (default) and Vietnamese translations across navigation, widgets, tables, charts, notifications, and error pages.
- **Customizable Widget Grid (`/home`):** Drag, resize, add, configure, and reset dashboard widgets (`react-grid-layout` + ECharts) persisted in browser `localStorage` (`miotgarden_widgets_v1`).
- **Local-First Preferences (`/settings`):** Theme, language, polling interval, chart smoothing/animation, notification muting, and custom CO₂ / temperature / humidity alert thresholds stored exclusively in `localStorage` (`miotgarden_prefs_v1`).

## Application Routes

All non-`/api/*` routes are served as a React Single-Page Application (SPA):

| Route | Description |
| --- | --- |
| `/` | Landing page with system summary and call-to-action links to `/home` and `/station` |
| `/home` | Main customizable dashboard with KPI cards, ECharts telemetry trends, alert feed, and station summary |
| `/station` | Read-only station directory with search, status filters, sortable `DataTable`, and View / CSV / JSON actions |
| `/station/:id` | Station detail view with time-range selector, 24h min/avg/max statistics, telemetry charts, status history, and export |
| `/settings` | Browser-local appearance, language, refresh interval, chart options, and alert threshold preferences |
| `/errors` | Friendly error and 404/500/503 view (supports `?code=`) with navigation back to `/home`, `/station`, and `/` |
| `/about` | Academic attribution, course metadata, team members, license, repository, and architecture summary |
| `/help` | Quick reference documentation and FAQs for telemetry, alerts, and exports |

## Tech Stack & Architecture

```text
ESP32-S3 Nodes ──(MQTT + LWT)──▶ Python Collector ──(SQLite WAL)──▶ FastAPI (PRAGMA query_only=ON)
                                                                          │
                                                                 JSON / CSV / Static SPA
                                                                          ▼
                                                             React 18 + Vite + ECharts
```

- **Frontend (`web/frontend/`):** React 18, TypeScript, Vite, React Router v6, TanStack React Query v5, Apache ECharts v5, `react-grid-layout`, Phosphor Icons, JetBrains Mono.
- **Backend (`web/backend/`):** Python 3.12, FastAPI, Uvicorn, standard-library `sqlite3` opened read-only (`PRAGMA query_only = ON`, `timeout=30`), serving `/api/*` and the built `frontend/dist` SPA.
- **Graceful Degradation:** Missing SQLite files, empty databases, or missing `telemetry` / `status` tables return clean empty responses instead of HTTP 500 errors.

## REST API Summary

All API endpoints are read-only (`GET` / `HEAD` / `OPTIONS`):

| Endpoint | Description |
| --- | --- |
| `GET /api/health` | Health check with `db_exists`, `db_path`, `telemetry_count`, and `station_count` |
| `GET /api/overview` | Fleet summary counts, station list, recent telemetry points, and recent hardware alerts |
| `GET /api/stations` | Filterable (`search`, `status=all\|online\|offline\|alert`) and sortable station list |
| `GET /api/stations/{node_id}` | Station metadata, latest sample, and 24-hour min/avg/max statistics |
| `GET /api/stations/{node_id}/telemetry` | Time-series telemetry (`range=1h\|6h\|24h\|7d\|30d\|all`, `from`, `to`, `limit`) |
| `GET /api/stations/{node_id}/status` | Connectivity / LWT status history (`limit`) |
| `GET /api/stations/{node_id}/export` | Downloadable `csv` or `json` export with `range`, `include_status`, and `tz` offset |
| `GET /api/alerts` | Hardware/sensor anomaly feed (`range`, `node_id`, `limit`) |

## Local Development

Run commands from the repository root (`miotGarden/`):

### 1. Backend (FastAPI + Uvicorn)

```bash
python -m venv .venv
source .venv/bin/activate        # On Windows PowerShell: .venv\Scripts\Activate.ps1
pip install -r web/backend/requirements.txt

export DB_PATH=./web/data/telemetry.db   # Optional; defaults to /data/telemetry.db
uvicorn backend.main:app --app-dir web --reload --host 127.0.0.1 --port 8000
```

### 2. Frontend (Vite Dev Server)

The Vite dev server proxies `/api/*` requests to `http://127.0.0.1:8000`.

```bash
npm --prefix web/frontend ci
npm --prefix web/frontend run dev
```

Open `http://localhost:5173` in your browser.

## Production Docker Build & Run

`web/Dockerfile` uses a multi-stage build (`node:22-alpine` to compile `web/frontend/dist`, followed by `python:3.12-slim` running Uvicorn on port `8000`).

```bash
# Build image from web/ context
docker build -t miotgarden-web -f web/Dockerfile web

# Run container mounting the collector's SQLite WAL directory read-only
docker run -d \
  --name miotgarden-web \
  -p 8000:8000 \
  -e DB_PATH=/data/telemetry.db \
  -v /path/to/collector/data:/data:ro \
  miotgarden-web
```

> **Note:** Mount the directory containing both `telemetry.db`, `telemetry.db-wal`, and `telemetry.db-shm` (or mount the shared collector volume) so SQLite WAL readers see the latest committed frames.

## Testing & Verification

Run all automated checks from the repository root (`miotGarden/`):

```bash
# Backend pytest suite
pytest web/backend/tests -v

# Frontend TypeScript check
npm --prefix web/frontend run typecheck

# Frontend Vitest + React Testing Library suite
npm --prefix web/frontend test

# Frontend production bundle
npm --prefix web/frontend run build
```
