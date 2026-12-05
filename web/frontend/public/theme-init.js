(function () {
  var PREFS_KEY = "miotgarden_prefs_v1";
  var THEME_KEY = "miotgarden_theme";
  var theme = "dark";

  try {
    var raw = window.localStorage.getItem(PREFS_KEY);
    if (raw) {
      var parsed = JSON.parse(raw);
      if (
        parsed &&
        typeof parsed === "object" &&
        (parsed.theme === "dark" || parsed.theme === "light" || parsed.theme === "auto")
      ) {
        theme = parsed.theme;
      }
    } else {
      var fallback = window.localStorage.getItem(THEME_KEY);
      if (fallback === "dark" || fallback === "light" || fallback === "auto") {
        theme = fallback;
      }
    }
  } catch (_err) {
    theme = "dark";
  }

  var resolved = theme;
  if (theme === "auto") {
    var prefersDark =
      typeof window.matchMedia === "function" &&
      window.matchMedia("(prefers-color-scheme: dark)").matches;
    resolved = prefersDark ? "dark" : "light";
  }

  var root = document.documentElement;
  root.dataset.theme = resolved;
  root.dataset.themePreference = theme;

  var meta = document.querySelector('meta[name="color-scheme"]');
  if (!meta) {
    meta = document.createElement("meta");
    meta.name = "color-scheme";
    document.head.appendChild(meta);
  }
  meta.content = theme === "auto" ? "light dark" : theme;
})();
