# miotGarden Web Dashboard — Development Checklist

Target release date: `2026-12-05`

## Phase 1: Governance, Backend & Container Foundation

| Task | Responsible Agent | Target Date | Status |
| --- | --- | --- | --- |
| Update root `.gitignore` to allow `web/**` and ignore build/cache/data artifacts | Agent 1 (`backend-architect`) | 2026-12-05 | [x] |
| Create `web/AGENTS.md` with architecture, design, Modern Web Guidance, and verification rules | Agent 1 (`backend-architect`) | 2026-12-05 | [x] |
| Create `web/CHECKLIST.md` tracking Phases 1–5 | Agent 1 (`backend-architect`) | 2026-12-05 | [x] |
| Create `web/backend/requirements.txt` with FastAPI, Uvicorn, pytest, httpx | Agent 1 (`backend-architect`) | 2026-12-05 | [x] |
| Implement `web/backend/db.py` with `PRAGMA query_only = ON` and graceful missing/empty DB handling | Agent 1 (`backend-architect`) | 2026-12-05 | [x] |
| Implement `web/backend/queries.py` & `web/backend/main.py` endpoints + SPA static serving | Agent 1 (`backend-architect`) | 2026-12-05 | [x] |
| Implement `web/backend/tests/test_api.py` and verify all tests pass with `pytest` | Agent 1 (`backend-architect`) | 2026-12-05 | [x] |
| Create multi-stage `web/Dockerfile` (`node:22-alpine` + `python:3.12-slim`) | Agent 1 (`backend-architect`) | 2026-12-05 | [x] |

## Phase 2: Frontend Architecture, Design System & Shared Components

| Task | Responsible Agent | Target Date | Status |
| --- | --- | --- | --- |
| Scaffold `web/frontend/` (Vite + React + TypeScript + router + test runner) | Agent 2 (`frontend-architect`) | 2026-12-05 | [x] |
| Implement `theme-init.js`, `light-dark()` + `prefers-color-scheme` fallbacks, Dark/Light/Auto themes | Agent 2 (`frontend-architect`) | 2026-12-05 | [x] |
| Implement bilingual EN/VI i18n dictionary (default EN) and `localStorage` preferences/thresholds store | Agent 2 (`frontend-architect`) | 2026-12-05 | [x] |
| Implement typed API client matching `web/backend/main.py` contracts | Agent 2 (`frontend-architect`) | 2026-12-05 | [x] |
| Build monotone green glassmorphism Zen CSS tokens and layout shell | Agent 3 (`ui-ux-pages`) | 2026-12-05 | [x] |
| Build responsive `@container` + sortable `<th scope="col"><button>` `DataTable` and native `<dialog>` modal | Agent 3 (`ui-ux-pages`) | 2026-12-05 | [x] |

## Phase 3: Dashboard Pages & Visualizations

| Task | Responsible Agent | Target Date | Status |
| --- | --- | --- | --- |
| Build Landing page (`/`) with quick overview and CTA to `/home` | Agent 3 (`ui-ux-pages`) | 2026-12-05 | [x] |
| Build Home dashboard (`/home`) with `localStorage`-backed customizable widgets and charts | Agent 3 (`ui-ux-pages`) | 2026-12-05 | [x] |
| Build Station management page (`/station`) with filtering, sorting, View + Export (CSV/JSON) only | Agent 3 (`ui-ux-pages`) | 2026-12-05 | [x] |
| Build Station detail page (`/station/:id`) with telemetry charts, 24h stats, status history, and export | Agent 3 (`ui-ux-pages`) | 2026-12-05 | [x] |
| Build Settings (`/settings`), Errors (`/errors`), About (`/about`), and Help (`/help`) pages | Agent 3 (`ui-ux-pages`) | 2026-12-05 | [x] |

## Phase 4: Verification, Testing & Documentation

| Task | Responsible Agent | Target Date | Status |
| --- | --- | --- | --- |
| Write and run frontend typecheck, unit/component tests, and production build | Agent 4 (`qa-verifier`) | 2026-12-05 | [x] |
| Verify responsive layout, accessibility (`<dialog>`, `<th scope="col"><button>`), themes, and EN/VI toggle | Agent 4 (`qa-verifier`) | 2026-12-05 | [x] |
| Create `web/README.md` and `web/CHANGELOG.md` | Agent 5 (`devops-docs`) | 2026-12-05 | [x] |

## Phase 5: Deployment & Live Validation

| Task | Responsible Agent | Target Date | Status |
| --- | --- | --- | --- |
| Merge `main` into `deploy` on `hungthinhcloud` (`/opt/docker/miotGarden`) | Agent 5 (`devops-docs`) | 2026-12-05 | [x] |
| Build & run dashboard container mounted to collector SQLite WAL volume and configure NPM proxy | Agent 5 (`devops-docs`) | 2026-12-05 | [x] |
| Run browser verification on `https://miotgarden.hungthinhcloud.freeddns.org` across all routes | Agent 4 (`qa-verifier`) | 2026-12-05 | [x] |
