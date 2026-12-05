"""Read-only SQLite WAL connection helpers for the miotGarden dashboard."""

from __future__ import annotations

import os
import sqlite3
from contextlib import contextmanager
from pathlib import Path
from typing import Iterator

DEFAULT_DB_PATH = "/data/telemetry.db"


def get_db_path() -> Path:
    """Return the configured SQLite database path from DB_PATH env or default."""
    raw = os.environ.get("DB_PATH", DEFAULT_DB_PATH).strip()
    return Path(raw or DEFAULT_DB_PATH)


def open_readonly_connection(db_path: str | Path | None = None) -> sqlite3.Connection | None:
    """Open a read-only SQLite connection with PRAGMA query_only = ON.

    Returns None when the database file does not exist so callers can return
    empty/graceful responses without raising errors.
    """
    path = Path(db_path) if db_path is not None else get_db_path()
    if not path.is_file():
        return None

    conn = sqlite3.connect(str(path), timeout=30, check_same_thread=False)
    conn.row_factory = sqlite3.Row
    conn.execute("PRAGMA query_only = ON")
    return conn


@contextmanager
def readonly_connection(db_path: str | Path | None = None) -> Iterator[sqlite3.Connection | None]:
    """Context manager yielding a read-only SQLite connection (or None) and closing it."""
    conn = open_readonly_connection(db_path)
    try:
        yield conn
    finally:
        if conn is not None:
            conn.close()


def get_existing_tables(conn: sqlite3.Connection | None) -> set[str]:
    """Return the set of table names present in the database."""
    if conn is None:
        return set()
    rows = conn.execute("SELECT name FROM sqlite_master WHERE type = 'table'").fetchall()
    return {str(row["name"]) for row in rows}
