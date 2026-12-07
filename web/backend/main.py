"""FastAPI application for the public read-only miotGarden web dashboard."""

from __future__ import annotations

import json
import os
import re
from pathlib import Path
from typing import Literal

from fastapi import FastAPI, HTTPException, Query, Response
from fastapi.middleware.cors import CORSMiddleware
from fastapi.responses import FileResponse, JSONResponse, PlainTextResponse
from fastapi.staticfiles import StaticFiles

from . import queries
from .db import get_db_path, readonly_connection

_ROOT_STATIC_FILES = frozenset(
    {
        "theme-init.js",
        "hcmut-logo.png",
        "favicon.svg",
        "favicon.ico",
    }
)
_SAFE_FILENAME_RE = re.compile(r"[^A-Za-z0-9._-]+")


def get_frontend_dist_dir() -> Path:
    """Resolve the built frontend dist directory from FRONTEND_DIST or default path."""
    raw = os.environ.get("FRONTEND_DIST", "").strip()
    if raw:
        return Path(raw)
    return Path(__file__).resolve().parents[1] / "frontend" / "dist"


def _configure_cors(app: FastAPI) -> None:
    raw_origins = os.environ.get("CORS_ORIGINS", "").strip()
    if not raw_origins:
        return
    origins = [origin.strip() for origin in raw_origins.split(",") if origin.strip()]
    if not origins:
        return
    app.add_middleware(
        CORSMiddleware,
        allow_origins=origins,
        allow_methods=["GET", "HEAD", "OPTIONS"],
        allow_headers=["*"],
    )


def create_app() -> FastAPI:
    """Create and configure the FastAPI application instance."""
    app = FastAPI(
        title="miotGarden Web Dashboard API",
        version="1.0.0",
        description="Public read-only telemetry and station status API for miotGarden.",
    )
    _configure_cors(app)

    @app.get("/api/health")
    def api_health() -> dict:
        db_path = get_db_path()
        with readonly_connection(db_path) as conn:
            return queries.get_health(conn, str(db_path))

    @app.get("/api/overview")
    def api_overview() -> dict:
        with readonly_connection() as conn:
            return queries.get_overview(conn)

    @app.get("/api/stations")
    def api_stations(
        search: str = Query(default=""),
        status: Literal["all", "online", "offline", "alert"] = Query(default="all"),
        sort_by: Literal[
            "node_id",
            "last_seen_at",
            "co2_ppm",
            "temperature_c",
            "humidity_rh",
            "rssi",
            "record_count",
            "label",
        ] = Query(default="node_id"),
        sort_dir: Literal["asc", "desc"] = Query(default="asc"),
    ) -> dict:
        with readonly_connection() as conn:
            return queries.get_stations(
                conn,
                search=search,
                status=status,
                sort_by=sort_by,
                sort_dir=sort_dir,
            )

    @app.get("/api/stations/{node_id}")
    def api_station_detail(node_id: str) -> dict:
        with readonly_connection() as conn:
            detail = queries.get_station_detail(conn, node_id)
        if detail is None:
            raise HTTPException(status_code=404, detail="Station not found")
        return detail

    @app.get("/api/stations/{node_id}/telemetry")
    def api_station_telemetry(
        node_id: str,
        range_key: Literal["1h", "6h", "24h", "7d", "30d", "all"] = Query(
            default="24h", alias="range"
        ),
        from_ts: str | None = Query(default=None, alias="from"),
        to_ts: str | None = Query(default=None, alias="to"),
        limit: int = Query(default=1000, ge=1, le=50000),
    ) -> dict:
        try:
            with readonly_connection() as conn:
                result = queries.get_station_telemetry(
                    conn,
                    node_id=node_id,
                    range_key=range_key,
                    from_ts=from_ts,
                    to_ts=to_ts,
                    limit=limit,
                )
        except ValueError as exc:
            raise HTTPException(status_code=422, detail=str(exc)) from exc

        if result is None:
            raise HTTPException(status_code=404, detail="Station not found")
        return result

    @app.get("/api/stations/{node_id}/status")
    def api_station_status(
        node_id: str,
        limit: int = Query(default=100, ge=1, le=5000),
    ) -> dict:
        with readonly_connection() as conn:
            result = queries.get_station_status(conn, node_id=node_id, limit=limit)
        if result is None:
            raise HTTPException(status_code=404, detail="Station not found")
        return result

    @app.get("/api/stations/{node_id}/export")
    def api_station_export(
        node_id: str,
        export_format: Literal["csv", "json"] = Query(default="csv", alias="format"),
        range_key: Literal["1h", "6h", "24h", "7d", "30d", "all"] = Query(
            default="24h", alias="range"
        ),
        from_ts: str | None = Query(default=None, alias="from"),
        to_ts: str | None = Query(default=None, alias="to"),
        include_status: bool = Query(default=True),
        tz: str = Query(default="+07:00"),
    ) -> Response:
        try:
            with readonly_connection() as conn:
                exported = queries.export_station_data(
                    conn,
                    node_id=node_id,
                    export_format=export_format,
                    range_key=range_key,
                    from_ts=from_ts,
                    to_ts=to_ts,
                    include_status=include_status,
                    tz_str=tz,
                )
        except ValueError as exc:
            raise HTTPException(status_code=422, detail=str(exc)) from exc

        if exported is None:
            raise HTTPException(status_code=404, detail="Station not found")

        safe_node = _SAFE_FILENAME_RE.sub("_", node_id) or "station"
        fmt, payload = exported
        if fmt == "json":
            filename = f"{safe_node}-telemetry.json"
            body = json.dumps(payload, indent=2)
            return Response(
                content=body,
                media_type="application/json; charset=utf-8",
                headers={"Content-Disposition": f'attachment; filename="{filename}"'},
            )

        filename = f"{safe_node}-telemetry.csv"
        csv_text = payload[0]["csv"] if payload else ""
        return PlainTextResponse(
            content=csv_text,
            media_type="text/csv; charset=utf-8",
            headers={"Content-Disposition": f'attachment; filename="{filename}"'},
        )

    @app.get("/api/alerts")
    def api_alerts(
        range_key: Literal["1h", "6h", "24h", "7d", "30d", "all"] = Query(
            default="24h", alias="range"
        ),
        node_id: str | None = Query(default=None),
        limit: int = Query(default=100, ge=1, le=2000),
    ) -> dict:
        with readonly_connection() as conn:
            items = queries.get_alerts(
                conn,
                range_key=range_key,
                node_id=node_id,
                limit=limit,
            )
        return {"items": items}

    @app.api_route("/api/{rest:path}", methods=["GET", "POST", "PUT", "PATCH", "DELETE"])
    def api_not_found(rest: str) -> JSONResponse:
        return JSONResponse(status_code=404, content={"detail": "Not Found"})

    dist_dir = get_frontend_dist_dir()
    assets_dir = dist_dir / "assets"
    if dist_dir.is_dir() and assets_dir.is_dir():
        app.mount("/assets", StaticFiles(directory=str(assets_dir)), name="frontend-assets")

    @app.get("/{full_path:path}", include_in_schema=False)
    def serve_spa(full_path: str) -> Response:
        current_dist = get_frontend_dist_dir()
        if not current_dist.is_dir():
            return JSONResponse(status_code=404, content={"detail": "Frontend build not found"})

        clean_name = full_path.lstrip("/")
        if clean_name in _ROOT_STATIC_FILES:
            candidate = current_dist / clean_name
            if candidate.is_file():
                return FileResponse(candidate)

        index_file = current_dist / "index.html"
        if index_file.is_file():
            return FileResponse(index_file)
        return JSONResponse(status_code=404, content={"detail": "Frontend entrypoint not found"})

    return app


app = create_app()
