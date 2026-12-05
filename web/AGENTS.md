# miotGarden Web Dashboard — Agent Rules & Architecture Contract

This document defines the shared rules, architecture contracts, UI/UX standards, and verification commands for the 5-agent team building the `miotGarden` web dashboard under `web/`.

## 1. Team Roles (5 Agents)

| Agent | Focus Area |
| --- | --- |
| Agent 1 (`backend-architect`) | `.gitignore`, `web/AGENTS.md`, `web/CHECKLIST.md`, FastAPI + SQLite WAL backend (`web/backend/`), `web/Dockerfile`, backend tests |
| Agent 2 (`frontend-architect`) | `web/frontend/` scaffolding, TypeScript types, API client, i18n (EN/VI), theme engine (`light-dark()` + `theme-init.js`), `localStorage` preferences, router |
| Agent 3 (`ui-ux-pages`) | Monotone green glassmorphism + Zen aesthetic CSS, shared UI primitives (`DataTable`, native `<dialog>`), `/`, `/home`, `/station`, `/station/:id`, `/settings`, `/errors`, `/about`, `/help` |
| Agent 4 (`qa-verifier`) | Frontend unit/component tests, API integration checks, accessibility & responsive layout verification, browser verification |
| Agent 5 (`devops-docs`) | `web/README.md`, `web/CHANGELOG.md`, Docker Compose / Nginx Proxy Manager deployment on `hungthinhcloud`, production verification |

## 2. Application Routes

All client routes are served as an SPA (non-`/api/*` requests resolve to `dist/index.html`):

- `/` — Landing page (project overview + CTA to `/home`)
- `/home` — Main dashboard with customizable widget layout & visualizations
- `/station` — Station list with filtering, sorting, and View / Export actions
- `/station/:id` — Station detail page (sensor history charts, 24h stats, status events, export)
- `/settings` — User preferences (theme, language, refresh interval, widget layout, alert thresholds)
- `/errors` — Friendly error / 404 page with navigation back to `/home`
- `/about` — Project metadata (HCMUT `CO3053` semester `261`, `2026 (c) HCMUT-CO3053-261-18`, MIT License, professor, team, repo)
- `/help` — Documentation, FAQs, troubleshooting, and support links

## 3. Public Read-Only Contract

- **No login or authentication**: all routes and API endpoints are publicly accessible without auth.
- **Read-only operations only**:
  - `/station` supports **View** and **Export (CSV/JSON)** actions only. Do **not** implement station edit or delete mutations.
  - All user preferences (widget layout, theme, language, refresh rate, client-side alert thresholds) are persisted exclusively in browser `localStorage` — never written to the server.
- **SQLite WAL read-only rule**:
  - Backend connections MUST set `PRAGMA query_only = ON` after opening SQLite (`timeout=30`, `row_factory=sqlite3.Row`).
  - Handle missing DB files, empty DBs, and missing tables gracefully without 500 errors.
  - Schema must stay compatible with `collector/db.py` (`telemetry` and `status` tables).

## 4. Visual Design & Bilingual Standards

- **Aesthetic**: Monotone green glassmorphism with Zen-like minimalism, balance, subtle blur/translucency, and "less text, more visuals".
- **Themes**: `Dark`, `Light`, and `Auto` (system preference), initialized early via `theme-init.js` to prevent flash of unstyled content.
- **Semantic Accents**: Keep primary palette monotone green; reserve semantic colors strictly for alert severities and status indicators (green = ok/online, amber/yellow = warning, red = critical/offline, blue = info).
- **Bilingual**: Full **EN** and **VI** translations across UI labels, navigation, tables, charts, and errors. Default language is **EN**.

## 5. Modern Web Guidance Compliance

- **Modals / Dialogs**: Use native `<dialog>` elements opened via `.showModal()`, supporting light-dismiss via `closedby="any"` plus a backdrop click fallback, and `overscroll-behavior: contain` on scrollable dialog bodies.
- **Tables (`DataTable`)**: Use semantic `<th scope="col"><button>` for sortable columns, responsive `@container` queries (card/compact stacking on narrow viewports), and accessible sort state (`aria-sort`).
- **Color & Theming**: Use CSS `light-dark()` paired with `color-scheme` and `@media (prefers-color-scheme: ...)` fallbacks for browser compatibility.
- **Accessibility & Responsive Design**: Keyboard-navigable controls, visible focus indicators, reduced-motion respect, and multi-device support (desktop, tablet, mobile).

## 6. Verification Commands

Run from repository root (`miotGarden/`):

```bash
# Backend tests
pytest web/backend/tests -v

# Frontend checks
npm --prefix web/frontend run typecheck
npm --prefix web/frontend test
npm --prefix web/frontend run build
```

## 7. Git Commit Convention

- Commit each completed milestone using the format:
  `[TOPIC] - [DESCRIPTION]`
  Example: `[WEB] - Initialize FastAPI read-only backend and repository governance`
- Never commit `node_modules/`, `dist/`, `__pycache__/`, `.pytest_cache/`, `.venv/`, or `web/data/`.
