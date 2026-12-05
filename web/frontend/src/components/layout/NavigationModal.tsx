import { Link, useLocation } from "react-router-dom";
import {
  Broadcast,
  GearSix,
  House,
  Info,
  Leaf,
  Question,
} from "@phosphor-icons/react";
import { Modal } from "../ui/Modal";
import { usePrefs } from "../../context/PrefsContext";

export interface NavigationModalProps {
  open: boolean;
  onClose: () => void;
}

const NAV_ITEMS = [
  { to: "/", labelKey: "nav.landing", Icon: Leaf, exact: true },
  { to: "/home", labelKey: "nav.home", Icon: House, exact: false },
  { to: "/station", labelKey: "nav.stations", Icon: Broadcast, exact: false },
  { to: "/settings", labelKey: "nav.settings", Icon: GearSix, exact: false },
  { to: "/about", labelKey: "nav.about", Icon: Info, exact: false },
  { to: "/help", labelKey: "nav.help", Icon: Question, exact: false },
] as const;

export function NavigationModal({ open, onClose }: NavigationModalProps) {
  const { t } = usePrefs();
  const { pathname } = useLocation();

  return (
    <Modal open={open} onClose={onClose} title={t("nav.title")}>
      <nav aria-label={t("nav.title")}>
        <ul className="nav-modal__list">
          {NAV_ITEMS.map(({ to, labelKey, Icon, exact }) => {
            const isActive = exact
              ? pathname === to
              : pathname === to || pathname.startsWith(`${to}/`);
            return (
              <li key={to}>
                <Link
                  to={to}
                  className="nav-modal__link"
                  aria-current={isActive ? "page" : undefined}
                  onClick={onClose}
                >
                  <span className="nav-modal__link-left">
                    <Icon size={18} weight="duotone" aria-hidden="true" />
                    <span>{t(labelKey)}</span>
                  </span>
                  <span className="tabular" style={{ fontSize: "0.75rem", opacity: 0.7 }}>
                    {to}
                  </span>
                </Link>
              </li>
            );
          })}
        </ul>
      </nav>
    </Modal>
  );
}
