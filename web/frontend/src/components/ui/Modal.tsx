import { useEffect, useId, useRef, type ReactNode } from "react";
import { X } from "@phosphor-icons/react";
import { usePrefs } from "../../context/PrefsContext";

export interface ModalProps {
  open: boolean;
  onClose: () => void;
  title: ReactNode;
  children: ReactNode;
  footer?: ReactNode;
  wide?: boolean;
  closeOnBackdrop?: boolean;
  closeLabel?: string;
}

function isPointerOutsideDialog(
  event: PointerEvent,
  dialog: HTMLDialogElement,
): boolean {
  const rect = dialog.getBoundingClientRect();
  return (
    event.clientX < rect.left ||
    event.clientX > rect.right ||
    event.clientY < rect.top ||
    event.clientY > rect.bottom
  );
}

export function Modal({
  open,
  onClose,
  title,
  children,
  footer,
  wide = false,
  closeOnBackdrop = true,
  closeLabel,
}: ModalProps) {
  const { t } = usePrefs();
  const dialogRef = useRef<HTMLDialogElement>(null);
  const titleId = useId();
  const onCloseRef = useRef(onClose);
  onCloseRef.current = onClose;

  useEffect(() => {
    const dialog = dialogRef.current;
    if (!dialog) return;

    if (open) {
      if (!dialog.open) {
        dialog.showModal();
      }
    } else if (dialog.open) {
      dialog.close();
    }
  }, [open]);

  useEffect(() => {
    const dialog = dialogRef.current;
    if (!dialog) return;

    const handleClose = () => {
      dialog.returnValue = "";
      onCloseRef.current();
    };

    dialog.addEventListener("close", handleClose);
    return () => {
      dialog.removeEventListener("close", handleClose);
    };
  }, []);

  useEffect(() => {
    const dialog = dialogRef.current;
    if (!dialog || !closeOnBackdrop) return;
    if (typeof HTMLDialogElement !== "undefined" && "closedBy" in HTMLDialogElement.prototype) {
      return;
    }

    let pressedOutside = false;
    const handlePointerDown = (event: PointerEvent) => {
      pressedOutside = isPointerOutsideDialog(event, dialog);
    };
    const handlePointerUp = (event: PointerEvent) => {
      if (pressedOutside && isPointerOutsideDialog(event, dialog)) {
        dialog.close();
      }
      pressedOutside = false;
    };

    dialog.addEventListener("pointerdown", handlePointerDown);
    dialog.addEventListener("pointerup", handlePointerUp);
    return () => {
      dialog.removeEventListener("pointerdown", handlePointerDown);
      dialog.removeEventListener("pointerup", handlePointerUp);
    };
  }, [closeOnBackdrop]);

  const dialogProps = closeOnBackdrop ? ({ closedby: "any" } as Record<string, string>) : {};

  return (
    <dialog
      ref={dialogRef}
      className={wide ? "zen-dialog zen-dialog--wide" : "zen-dialog"}
      aria-labelledby={titleId}
      {...dialogProps}
    >
      <div className="zen-dialog__header">
        <h1 id={titleId} className="zen-dialog__title">
          {title}
        </h1>
        <button
          type="button"
          className="zen-dialog__close"
          onClick={() => dialogRef.current?.close()}
          aria-label={closeLabel ?? t("nav.close")}
        >
          <X size={18} weight="bold" aria-hidden="true" />
        </button>
      </div>
      <div className="zen-dialog__body">{children}</div>
      {footer ? <div className="zen-dialog__footer">{footer}</div> : null}
    </dialog>
  );
}
