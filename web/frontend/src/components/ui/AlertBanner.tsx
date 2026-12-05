import type { ReactNode } from "react";
import { CheckCircle, Info, Warning, WarningOctagon } from "@phosphor-icons/react";

export type AlertBannerVariant = "critical" | "warning" | "info" | "ok";

export interface AlertBannerProps {
  variant?: AlertBannerVariant;
  title: string;
  description?: string;
  action?: ReactNode;
}

const ICONS = {
  critical: WarningOctagon,
  warning: Warning,
  info: Info,
  ok: CheckCircle,
} as const;

export function AlertBanner({
  variant = "info",
  title,
  description,
  action,
}: AlertBannerProps) {
  const Icon = ICONS[variant];
  return (
    <div
      className={`alert-banner alert-banner--${variant}`}
      role={variant === "critical" ? "alert" : "status"}
    >
      <div className="alert-banner__content">
        <Icon size={20} weight="bold" aria-hidden="true" />
        <div>
          <div className="alert-banner__title">{title}</div>
          {description ? (
            <div className="alert-banner__desc">{description}</div>
          ) : null}
        </div>
      </div>
      {action ? <div>{action}</div> : null}
    </div>
  );
}
