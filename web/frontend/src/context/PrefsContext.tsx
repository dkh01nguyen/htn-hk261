import {
  createContext,
  useCallback,
  useContext,
  useEffect,
  useMemo,
  useState,
  type ReactNode,
} from "react";
import { translate, type Language } from "../i18n";

export type ThemePreference = "dark" | "light" | "auto";
export type ResolvedTheme = "dark" | "light";

export interface ThresholdPrefs {
  co2Warn: number;
  co2Crit: number;
  tempMin: number;
  tempMax: number;
  rhMin: number;
  rhMax: number;
}

export interface UserPrefs {
  theme: ThemePreference;
  language: Language;
  refreshMs: number;
  chartSmooth: boolean;
  chartAnimate: boolean;
  notifSilent: boolean;
  thresholds: ThresholdPrefs;
}

export const PREFS_STORAGE_KEY = "miotgarden_prefs_v1";
export const LEGACY_THEME_KEY = "miotgarden_theme";

export const DEFAULT_THRESHOLDS: ThresholdPrefs = {
  co2Warn: 1000,
  co2Crit: 1500,
  tempMin: 15,
  tempMax: 35,
  rhMin: 30,
  rhMax: 85,
};

export const DEFAULT_PREFS: UserPrefs = {
  theme: "dark",
  language: "en",
  refreshMs: 10000,
  chartSmooth: true,
  chartAnimate: true,
  notifSilent: false,
  thresholds: { ...DEFAULT_THRESHOLDS },
};

function getSystemDarkMatches(): boolean {
  if (typeof window === "undefined" || typeof window.matchMedia !== "function") {
    return true;
  }
  return window.matchMedia("(prefers-color-scheme: dark)").matches;
}

function isThemePreference(value: unknown): value is ThemePreference {
  return value === "dark" || value === "light" || value === "auto";
}

function isLanguage(value: unknown): value is Language {
  return value === "en" || value === "vi";
}

function sanitizeNumber(value: unknown, fallback: number): number {
  return typeof value === "number" && Number.isFinite(value) ? value : fallback;
}

function parseStoredPrefs(raw: string | null): UserPrefs {
  if (!raw) {
    try {
      const legacyTheme = window.localStorage.getItem(LEGACY_THEME_KEY);
      if (isThemePreference(legacyTheme)) {
        return { ...DEFAULT_PREFS, theme: legacyTheme };
      }
    } catch {
      // ignore storage errors
    }
    return { ...DEFAULT_PREFS, thresholds: { ...DEFAULT_THRESHOLDS } };
  }

  try {
    const parsed = JSON.parse(raw) as Partial<UserPrefs> | null;
    if (!parsed || typeof parsed !== "object") {
      return { ...DEFAULT_PREFS, thresholds: { ...DEFAULT_THRESHOLDS } };
    }
    const rawThresh = parsed.thresholds;
    return {
      theme: isThemePreference(parsed.theme) ? parsed.theme : DEFAULT_PREFS.theme,
      language: isLanguage(parsed.language) ? parsed.language : DEFAULT_PREFS.language,
      refreshMs:
        typeof parsed.refreshMs === "number" && Number.isFinite(parsed.refreshMs) && parsed.refreshMs >= 0
          ? parsed.refreshMs
          : DEFAULT_PREFS.refreshMs,
      chartSmooth:
        typeof parsed.chartSmooth === "boolean" ? parsed.chartSmooth : DEFAULT_PREFS.chartSmooth,
      chartAnimate:
        typeof parsed.chartAnimate === "boolean" ? parsed.chartAnimate : DEFAULT_PREFS.chartAnimate,
      notifSilent:
        typeof parsed.notifSilent === "boolean" ? parsed.notifSilent : DEFAULT_PREFS.notifSilent,
      thresholds: {
        co2Warn: sanitizeNumber(rawThresh?.co2Warn, DEFAULT_THRESHOLDS.co2Warn),
        co2Crit: sanitizeNumber(rawThresh?.co2Crit, DEFAULT_THRESHOLDS.co2Crit),
        tempMin: sanitizeNumber(rawThresh?.tempMin, DEFAULT_THRESHOLDS.tempMin),
        tempMax: sanitizeNumber(rawThresh?.tempMax, DEFAULT_THRESHOLDS.tempMax),
        rhMin: sanitizeNumber(rawThresh?.rhMin, DEFAULT_THRESHOLDS.rhMin),
        rhMax: sanitizeNumber(rawThresh?.rhMax, DEFAULT_THRESHOLDS.rhMax),
      },
    };
  } catch {
    return { ...DEFAULT_PREFS, thresholds: { ...DEFAULT_THRESHOLDS } };
  }
}

function loadInitialPrefs(): UserPrefs {
  if (typeof window === "undefined") {
    return { ...DEFAULT_PREFS, thresholds: { ...DEFAULT_THRESHOLDS } };
  }
  try {
    return parseStoredPrefs(window.localStorage.getItem(PREFS_STORAGE_KEY));
  } catch {
    return { ...DEFAULT_PREFS, thresholds: { ...DEFAULT_THRESHOLDS } };
  }
}

function applyDocumentTheme(theme: ThemePreference, systemDark: boolean): ResolvedTheme {
  const resolved: ResolvedTheme =
    theme === "auto" ? (systemDark ? "dark" : "light") : theme;

  if (typeof document !== "undefined") {
    const root = document.documentElement;
    root.dataset.theme = resolved;
    root.dataset.themePreference = theme;

    let meta = document.querySelector<HTMLMetaElement>('meta[name="color-scheme"]');
    if (!meta) {
      meta = document.createElement("meta");
      meta.name = "color-scheme";
      document.head.appendChild(meta);
    }
    meta.content = theme === "auto" ? "light dark" : theme;
  }

  return resolved;
}

export interface PrefsContextValue {
  prefs: UserPrefs;
  resolvedTheme: ResolvedTheme;
  setTheme: (theme: ThemePreference) => void;
  toggleTheme: () => void;
  setLanguage: (language: Language) => void;
  toggleLanguage: () => void;
  updatePrefs: (patch: Partial<Omit<UserPrefs, "thresholds">>) => void;
  updateThresholds: (patch: Partial<ThresholdPrefs>) => void;
  resetPrefs: () => void;
  t: (key: string, params?: Record<string, string | number>) => string;
}

const PrefsContext = createContext<PrefsContextValue | null>(null);

export function PrefsProvider({ children }: { children: ReactNode }) {
  const [prefs, setPrefs] = useState<UserPrefs>(loadInitialPrefs);
  const [systemDark, setSystemDark] = useState<boolean>(getSystemDarkMatches);

  useEffect(() => {
    if (typeof window === "undefined" || typeof window.matchMedia !== "function") {
      return;
    }
    const mql = window.matchMedia("(prefers-color-scheme: dark)");
    setSystemDark(mql.matches);
    const onChange = (event: MediaQueryListEvent) => {
      setSystemDark(event.matches);
    };
    if (typeof mql.addEventListener === "function") {
      mql.addEventListener("change", onChange);
      return () => mql.removeEventListener("change", onChange);
    }
    mql.addListener(onChange);
    return () => mql.removeListener(onChange);
  }, []);

  const resolvedTheme = useMemo<ResolvedTheme>(
    () => applyDocumentTheme(prefs.theme, systemDark),
    [prefs.theme, systemDark],
  );

  useEffect(() => {
    if (typeof document !== "undefined") {
      document.documentElement.lang = prefs.language;
    }
  }, [prefs.language]);

  useEffect(() => {
    if (typeof window === "undefined") {
      return;
    }
    try {
      window.localStorage.setItem(PREFS_STORAGE_KEY, JSON.stringify(prefs));
    } catch {
      // ignore write failures in restricted browsing contexts
    }
  }, [prefs]);

  useEffect(() => {
    if (typeof window === "undefined") {
      return;
    }
    const onStorage = (event: StorageEvent) => {
      if (event.key === PREFS_STORAGE_KEY) {
        setPrefs(parseStoredPrefs(event.newValue));
      }
    };
    window.addEventListener("storage", onStorage);
    return () => window.removeEventListener("storage", onStorage);
  }, []);

  const setTheme = useCallback((theme: ThemePreference) => {
    setPrefs((prev) => ({ ...prev, theme }));
  }, []);

  const toggleTheme = useCallback(() => {
    setPrefs((prev) => {
      const currentResolved: ResolvedTheme =
        prev.theme === "auto" ? (systemDark ? "dark" : "light") : prev.theme;
      const nextTheme: ThemePreference = currentResolved === "dark" ? "light" : "dark";
      return { ...prev, theme: nextTheme };
    });
  }, [systemDark]);

  const setLanguage = useCallback((language: Language) => {
    setPrefs((prev) => ({ ...prev, language }));
  }, []);

  const toggleLanguage = useCallback(() => {
    setPrefs((prev) => ({
      ...prev,
      language: prev.language === "en" ? "vi" : "en",
    }));
  }, []);

  const updatePrefs = useCallback((patch: Partial<Omit<UserPrefs, "thresholds">>) => {
    setPrefs((prev) => ({ ...prev, ...patch }));
  }, []);

  const updateThresholds = useCallback((patch: Partial<ThresholdPrefs>) => {
    setPrefs((prev) => ({
      ...prev,
      thresholds: { ...prev.thresholds, ...patch },
    }));
  }, []);

  const resetPrefs = useCallback(() => {
    setPrefs({ ...DEFAULT_PREFS, thresholds: { ...DEFAULT_THRESHOLDS } });
  }, []);

  const t = useCallback(
    (key: string, params?: Record<string, string | number>) =>
      translate(prefs.language, key, params),
    [prefs.language],
  );

  const value = useMemo<PrefsContextValue>(
    () => ({
      prefs,
      resolvedTheme,
      setTheme,
      toggleTheme,
      setLanguage,
      toggleLanguage,
      updatePrefs,
      updateThresholds,
      resetPrefs,
      t,
    }),
    [
      prefs,
      resolvedTheme,
      setTheme,
      toggleTheme,
      setLanguage,
      toggleLanguage,
      updatePrefs,
      updateThresholds,
      resetPrefs,
      t,
    ],
  );

  return <PrefsContext.Provider value={value}>{children}</PrefsContext.Provider>;
}

export function usePrefs(): PrefsContextValue {
  const ctx = useContext(PrefsContext);
  if (!ctx) {
    throw new Error("usePrefs must be used inside PrefsProvider");
  }
  return ctx;
}
