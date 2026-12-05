import { usePrefs } from "../../context/PrefsContext";

export function HcmutLogoLink() {
  const { t } = usePrefs();
  return (
    <a
      href="https://hcmut.edu.vn"
      target="_blank"
      rel="noopener noreferrer"
      className="hcmut-badge"
      aria-label={t("footer.hcmutLabel")}
    >
      <img src="/hcmut-logo.png" alt="HCMUT logo" width={22} height={22} />
      <span>HCMUT</span>
    </a>
  );
}
