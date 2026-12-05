import { useEffect, useRef } from "react";
import * as echarts from "echarts";
import type { EChartsCoreOption, ECharts } from "echarts";
import { usePrefs, type ResolvedTheme } from "../../context/PrefsContext";

export interface ChartCanvasProps {
  option: EChartsCoreOption | null;
  height?: number;
  ariaLabel: string;
  caption?: string;
  emptyText?: string;
  loading?: boolean;
}

export function getChartThemeTokens(theme: ResolvedTheme) {
  if (theme === "dark") {
    return {
      textColor: "#9ec4ad",
      titleColor: "#e7f6ec",
      axisLineColor: "rgba(134, 239, 172, 0.22)",
      splitLineColor: "rgba(134, 239, 172, 0.09)",
      tooltipBg: "rgba(11, 30, 20, 0.94)",
      tooltipBorder: "rgba(134, 239, 172, 0.28)",
      accent: "#22c55e",
      secondary: "#4ade80",
      info: "#60a5fa",
      warn: "#fbbf24",
      danger: "#f87171",
    };
  }
  return {
    textColor: "#355844",
    titleColor: "#0b2417",
    axisLineColor: "rgba(21, 128, 61, 0.24)",
    splitLineColor: "rgba(21, 128, 61, 0.1)",
    tooltipBg: "rgba(255, 255, 255, 0.96)",
    tooltipBorder: "rgba(21, 128, 61, 0.25)",
    accent: "#15803d",
    secondary: "#16a34a",
    info: "#1d4ed8",
    warn: "#b45309",
    danger: "#b91c1c",
  };
}

export function ChartCanvas({
  option,
  height = 280,
  ariaLabel,
  caption,
  emptyText,
  loading = false,
}: ChartCanvasProps) {
  const { resolvedTheme, prefs, t } = usePrefs();
  const containerRef = useRef<HTMLDivElement>(null);
  const chartRef = useRef<ECharts | null>(null);

  useEffect(() => {
    const el = containerRef.current;
    if (!el || !option) return;

    const chart = echarts.init(el, undefined, { renderer: "canvas" });
    chartRef.current = chart;

    const observer = new ResizeObserver(() => {
      chart.resize();
    });
    observer.observe(el);

    return () => {
      observer.disconnect();
      chart.dispose();
      chartRef.current = null;
    };
  }, [Boolean(option)]);

  useEffect(() => {
    const chart = chartRef.current;
    if (!chart || !option) return;

    const tokens = getChartThemeTokens(resolvedTheme);
    const themedOption: EChartsCoreOption = {
      animation: prefs.chartAnimate,
      textStyle: {
        color: tokens.textColor,
        fontFamily: 'system-ui, -apple-system, BlinkMacSystemFont, "Segoe UI", sans-serif',
      },
      tooltip: {
        backgroundColor: tokens.tooltipBg,
        borderColor: tokens.tooltipBorder,
        textStyle: { color: tokens.titleColor },
      },
      ...option,
    };

    chart.setOption(themedOption, { notMerge: true });
  }, [option, resolvedTheme, prefs.chartAnimate]);

  if (loading) {
    return (
      <div
        className="skeleton"
        style={{ height, width: "100%" }}
        aria-busy="true"
        aria-label={t("app.loading")}
      />
    );
  }

  if (!option) {
    return (
      <div className="chart-empty" style={{ minBlockSize: height }}>
        {emptyText ?? t("app.noData")}
      </div>
    );
  }

  return (
    <figure className="chart-figure">
      <div
        ref={containerRef}
        className="chart-canvas"
        style={{ height }}
        role="img"
        aria-label={ariaLabel}
      />
      {caption ? (
        <figcaption className="visually-hidden">{caption}</figcaption>
      ) : null}
    </figure>
  );
}
