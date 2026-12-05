import translations from "./translations.json";

export type Language = "en" | "vi";

export type TranslationDictionary = typeof translations.en;

function resolvePath(obj: unknown, path: string): string | undefined {
  const parts = path.split(".");
  let current: unknown = obj;
  for (const part of parts) {
    if (current && typeof current === "object" && part in current) {
      current = (current as Record<string, unknown>)[part];
    } else {
      return undefined;
    }
  }
  return typeof current === "string" ? current : undefined;
}

export function translate(
  language: Language,
  key: string,
  params?: Record<string, string | number>,
): string {
  const dict = translations[language] ?? translations.en;
  const fallbackDict = translations.en;
  let template = resolvePath(dict, key) ?? resolvePath(fallbackDict, key) ?? key;

  if (params) {
    for (const [paramKey, paramValue] of Object.entries(params)) {
      template = template.replace(
        new RegExp(`\\{\\{${paramKey}\\}\\}`, "g"),
        String(paramValue),
      );
    }
  }
  return template;
}

export { translations };
