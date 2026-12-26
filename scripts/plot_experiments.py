#!/usr/bin/env python3
"""Faz 3 deney sonuçlarından (CSV) 300 DPI Türkçe performans grafikleri üretir.

CSV sütunları src/metrics.c içindeki METRICS_CSV_HEADER tanımıyla birebir eşleşir.
Varsayılan girdi: logs/metrics.csv
Varsayılan çıktı dizini: docs/figures
"""

import argparse
import csv
import os
import sys

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt

REQUIRED_COLUMNS = [
    "experiment",
    "elapsed_sec",
    "produced",
    "consumed",
    "throughput_prod_s",
    "throughput_cons_s",
    "avg_prod_wait_ms",
    "avg_cons_wait_ms",
    "avg_block_ms",
    "total_block_ms",
    "deadlocks",
    "deadlocks_per_min",
    "cpu_user_s",
    "cpu_sys_s",
    "cpu_pct",
]


def _configure_style() -> None:
    plt.rcParams["font.family"] = "sans-serif"
    plt.rcParams["font.sans-serif"] = ["DejaVu Sans"]
    plt.rcParams["axes.unicode_minus"] = False
    plt.rcParams["axes.edgecolor"] = "#94A3B8"
    plt.rcParams["axes.linewidth"] = 0.9


def _load_metrics(csv_path: str) -> list[dict]:
    if not os.path.isfile(csv_path):
        print(f"Hata: CSV dosyası bulunamadı: {csv_path}", file=sys.stderr)
        sys.exit(1)

    with open(csv_path, "r", encoding="utf-8", newline="") as f:
        reader = csv.DictReader(f)
        if not reader.fieldnames:
            print(f"Hata: CSV başlık satırı boş: {csv_path}", file=sys.stderr)
            sys.exit(1)

        missing = [col for col in REQUIRED_COLUMNS if col not in reader.fieldnames]
        if missing:
            print(
                f"Hata: CSV içinde eksik sütun(lar): {', '.join(missing)}",
                file=sys.stderr,
            )
            sys.exit(1)

        rows: list[dict] = []
        for idx, raw in enumerate(reader, start=2):
            if not raw or not any((v or "").strip() for v in raw.values()):
                continue
            try:
                elapsed = float(raw["elapsed_sec"])
                produced = int(float(raw["produced"]))
                consumed = int(float(raw["consumed"]))
                tp_prod = float(raw["throughput_prod_s"])
                tp_cons = float(raw["throughput_cons_s"])
                tp_total = (produced + consumed) / elapsed if elapsed > 0.0 else (tp_prod + tp_cons)
                rows.append(
                    {
                        "experiment": raw["experiment"].strip(),
                        "elapsed_sec": elapsed,
                        "produced": produced,
                        "consumed": consumed,
                        "throughput_prod_s": tp_prod,
                        "throughput_cons_s": tp_cons,
                        "throughput_total_s": tp_total,
                        "avg_prod_wait_ms": float(raw["avg_prod_wait_ms"]),
                        "avg_cons_wait_ms": float(raw["avg_cons_wait_ms"]),
                        "avg_block_ms": float(raw["avg_block_ms"]),
                        "total_block_ms": float(raw["total_block_ms"]),
                        "deadlocks": int(float(raw["deadlocks"])),
                        "deadlocks_per_min": float(raw["deadlocks_per_min"]),
                        "cpu_user_s": float(raw["cpu_user_s"]),
                        "cpu_sys_s": float(raw["cpu_sys_s"]),
                        "cpu_pct": float(raw["cpu_pct"]),
                    }
                )
            except ValueError as exc:
                print(
                    f"Hata: {csv_path} dosyasının {idx}. satırında geçersiz sayısal değer: {exc}",
                    file=sys.stderr,
                )
                sys.exit(1)

    if not rows:
        print(f"Hata: CSV dosyasında geçerli deney satırı bulunamadı: {csv_path}", file=sys.stderr)
        sys.exit(1)

    return rows


def _annotate_bars(ax, bars, fmt: str = "{:.1f}", fontsize: float = 8.5) -> None:
    for bar in bars:
        height = bar.get_height()
        ax.annotate(
            fmt.format(height),
            xy=(bar.get_x() + bar.get_width() / 2.0, height),
            xytext=(0, 3),
            textcoords="offset points",
            ha="center",
            va="bottom",
            fontsize=fontsize,
            color="#1E293B",
        )


def _apply_ylim(ax, values: list[float], factor: float = 1.2) -> None:
    max_val = max(values) if values else 0.0
    ax.set_ylim(0, max_val * factor if max_val > 0.0 else 1.0)


def _style_axes(ax) -> None:
    ax.grid(axis="y", linestyle="--", linewidth=0.7, alpha=0.55, color="#CBD5E1")
    ax.set_axisbelow(True)
    ax.spines["top"].set_visible(False)
    ax.spines["right"].set_visible(False)


def _plot_throughput(rows: list[dict], outdir: str) -> str:
    labels = [r["experiment"] for r in rows]
    prod = [r["throughput_prod_s"] for r in rows]
    cons = [r["throughput_cons_s"] for r in rows]
    total = [r["throughput_total_s"] for r in rows]

    x = list(range(len(labels)))
    width = 0.25

    fig, ax = plt.subplots(figsize=(10.5, 5.8))
    fig.patch.set_facecolor("#FFFFFF")

    b1 = ax.bar([i - width for i in x], prod, width, label="Üretim Hızı", color="#1976D2", edgecolor="#0D47A1", linewidth=0.6)
    b2 = ax.bar(x, cons, width, label="Tüketim Hızı", color="#2E7D32", edgecolor="#1B5E20", linewidth=0.6)
    b3 = ax.bar([i + width for i in x], total, width, label="Toplam İşlem Hızı", color="#F57C00", edgecolor="#E65100", linewidth=0.6)

    _annotate_bars(ax, b1, "{:.1f}", fontsize=8.0)
    _annotate_bars(ax, b2, "{:.1f}", fontsize=8.0)
    _annotate_bars(ax, b3, "{:.1f}", fontsize=8.0)

    ax.set_title("Deneylere Göre Üretim, Tüketim ve Toplam İşlem Hızı", fontsize=13.5, fontweight="bold", color="#0F172A", pad=12)
    ax.set_xlabel("Deney", fontsize=11, color="#1E293B", labelpad=8)
    ax.set_ylabel("İşlem Hızı (işlem/sn)", fontsize=11, color="#1E293B", labelpad=8)
    ax.set_xticks(x)
    ax.set_xticklabels(labels, fontsize=9.8)
    _apply_ylim(ax, prod + cons + total)
    _style_axes(ax)
    ax.legend(frameon=True, facecolor="#F8FAFC", edgecolor="#CBD5E1", fontsize=9.5, loc="upper right")

    fig.tight_layout()
    out_path = os.path.join(outdir, "exp_throughput.png")
    fig.savefig(out_path, dpi=300, facecolor="#FFFFFF", bbox_inches="tight", pad_inches=0.15)
    plt.close(fig)
    return out_path


def _plot_wait_block(rows: list[dict], outdir: str) -> str:
    labels = [r["experiment"] for r in rows]
    avg_pw = [r["avg_prod_wait_ms"] for r in rows]
    avg_cw = [r["avg_cons_wait_ms"] for r in rows]
    avg_bl = [r["avg_block_ms"] for r in rows]

    x = list(range(len(labels)))
    width = 0.25

    fig, ax = plt.subplots(figsize=(10.5, 5.8))
    fig.patch.set_facecolor("#FFFFFF")

    b1 = ax.bar([i - width for i in x], avg_pw, width, label="Ort. Üretim Bekleme", color="#3949AB", edgecolor="#1A237E", linewidth=0.6)
    b2 = ax.bar(x, avg_cw, width, label="Ort. Tüketim Bekleme", color="#00897B", edgecolor="#004D40", linewidth=0.6)
    b3 = ax.bar([i + width for i in x], avg_bl, width, label="Ort. Bloke Süresi", color="#D84315", edgecolor="#BF360C", linewidth=0.6)

    _annotate_bars(ax, b1, "{:.2f}", fontsize=7.8)
    _annotate_bars(ax, b2, "{:.2f}", fontsize=7.8)
    _annotate_bars(ax, b3, "{:.2f}", fontsize=7.8)

    ax.set_title("Deneylere Göre Ortalama Bekleme ve Bloke Olma Süreleri", fontsize=13.5, fontweight="bold", color="#0F172A", pad=12)
    ax.set_xlabel("Deney", fontsize=11, color="#1E293B", labelpad=8)
    ax.set_ylabel("Ortalama Süre (ms)", fontsize=11, color="#1E293B", labelpad=8)
    ax.set_xticks(x)
    ax.set_xticklabels(labels, fontsize=9.8)
    _apply_ylim(ax, avg_pw + avg_cw + avg_bl)
    _style_axes(ax)
    ax.legend(frameon=True, facecolor="#F8FAFC", edgecolor="#CBD5E1", fontsize=9.5, loc="upper left")

    fig.tight_layout()
    out_path = os.path.join(outdir, "exp_wait_block.png")
    fig.savefig(out_path, dpi=300, facecolor="#FFFFFF", bbox_inches="tight", pad_inches=0.15)
    plt.close(fig)
    return out_path


def _plot_deadlocks(rows: list[dict], outdir: str) -> str:
    labels = [r["experiment"] for r in rows]
    dl_count = [r["deadlocks"] for r in rows]
    dl_rate = [r["deadlocks_per_min"] for r in rows]

    x = list(range(len(labels)))

    fig, (ax1, ax2) = plt.subplots(1, 2, figsize=(12.8, 5.4))
    fig.patch.set_facecolor("#FFFFFF")

    b1 = ax1.bar(x, dl_count, width=0.55, color="#C62828", edgecolor="#7F0000", linewidth=0.7)
    _annotate_bars(ax1, b1, "{:.0f}", fontsize=9.0)
    ax1.set_title("Toplam Kilitlenme Sayısı", fontsize=12.5, fontweight="bold", color="#0F172A", pad=10)
    ax1.set_xlabel("Deney", fontsize=10.5, color="#1E293B", labelpad=7)
    ax1.set_ylabel("Kilitlenme Sayısı (adet)", fontsize=10.5, color="#1E293B", labelpad=7)
    ax1.set_xticks(x)
    ax1.set_xticklabels(labels, fontsize=9.3, rotation=15 if len(labels) > 5 else 0)
    _apply_ylim(ax1, [float(v) for v in dl_count])
    _style_axes(ax1)

    b2 = ax2.bar(x, dl_rate, width=0.55, color="#EF6C00", edgecolor="#BF360C", linewidth=0.7)
    _annotate_bars(ax2, b2, "{:.2f}", fontsize=8.8)
    ax2.set_title("Kilitlenme Sıklığı (olay/dk)", fontsize=12.5, fontweight="bold", color="#0F172A", pad=10)
    ax2.set_xlabel("Deney", fontsize=10.5, color="#1E293B", labelpad=7)
    ax2.set_ylabel("Sıklık (olay/dk)", fontsize=10.5, color="#1E293B", labelpad=7)
    ax2.set_xticks(x)
    ax2.set_xticklabels(labels, fontsize=9.3, rotation=15 if len(labels) > 5 else 0)
    _apply_ylim(ax2, dl_rate)
    _style_axes(ax2)

    fig.suptitle("Deneylere Göre Kilitlenme (Deadlock) Sayısı ve Sıklığı", fontsize=14, fontweight="bold", color="#0F172A", y=0.99)
    fig.tight_layout(rect=[0, 0, 1, 0.94])

    out_path = os.path.join(outdir, "exp_deadlocks.png")
    fig.savefig(out_path, dpi=300, facecolor="#FFFFFF", bbox_inches="tight", pad_inches=0.15)
    plt.close(fig)
    return out_path


def _plot_cpu(rows: list[dict], outdir: str) -> str:
    labels = [r["experiment"] for r in rows]
    cpu_user = [r["cpu_user_s"] for r in rows]
    cpu_sys = [r["cpu_sys_s"] for r in rows]
    cpu_pct = [r["cpu_pct"] for r in rows]

    x = list(range(len(labels)))
    width = 0.34

    fig, (ax1, ax2) = plt.subplots(1, 2, figsize=(12.8, 5.6))
    fig.patch.set_facecolor("#FFFFFF")

    b1 = ax1.bar([i - width / 2.0 for i in x], cpu_user, width, label="Kullanıcı CPU (sn)", color="#1565C0", edgecolor="#0D47A1", linewidth=0.7)
    b2 = ax1.bar([i + width / 2.0 for i in x], cpu_sys, width, label="Sistem CPU (sn)", color="#7B1FA2", edgecolor="#4A148C", linewidth=0.7)
    _annotate_bars(ax1, b1, "{:.2f}", fontsize=8.0)
    _annotate_bars(ax1, b2, "{:.2f}", fontsize=8.0)
    ax1.set_title("Kullanıcı ve Sistem CPU Süresi", fontsize=12.5, fontweight="bold", color="#0F172A", pad=10)
    ax1.set_xlabel("Deney", fontsize=10.5, color="#1E293B", labelpad=7)
    ax1.set_ylabel("CPU Süresi (sn)", fontsize=10.5, color="#1E293B", labelpad=7)
    ax1.set_xticks(x)
    ax1.set_xticklabels(labels, fontsize=9.3, rotation=15 if len(labels) > 5 else 0)
    _apply_ylim(ax1, cpu_user + cpu_sys)
    _style_axes(ax1)
    ax1.legend(frameon=True, facecolor="#F8FAFC", edgecolor="#CBD5E1", fontsize=9.0, loc="upper left")

    b3 = ax2.bar(x, cpu_pct, width=0.55, color="#00838F", edgecolor="#006064", linewidth=0.7)
    _annotate_bars(ax2, b3, "{:.1f}%", fontsize=8.6)
    ax2.set_title("Yaklaşık CPU Kullanımı (%) *", fontsize=12.5, fontweight="bold", color="#0F172A", pad=10)
    ax2.set_xlabel("Deney", fontsize=10.5, color="#1E293B", labelpad=7)
    ax2.set_ylabel("CPU Kullanımı (%)", fontsize=10.5, color="#1E293B", labelpad=7)
    ax2.set_xticks(x)
    ax2.set_xticklabels(labels, fontsize=9.3, rotation=15 if len(labels) > 5 else 0)
    _apply_ylim(ax2, cpu_pct)
    _style_axes(ax2)

    fig.suptitle("Deneylere Göre CPU Süreleri ve Kullanım Yüzdesi", fontsize=14, fontweight="bold", color="#0F172A", y=0.99)
    fig.text(
        0.5,
        0.015,
        "* Çok çekirdekli sistemlerde toplam CPU yüzdesi %100'ü aşabilir.",
        ha="center",
        va="bottom",
        fontsize=9.0,
        style="italic",
        color="#475569",
    )
    fig.tight_layout(rect=[0, 0.04, 1, 0.94])

    out_path = os.path.join(outdir, "exp_cpu.png")
    fig.savefig(out_path, dpi=300, facecolor="#FFFFFF", bbox_inches="tight", pad_inches=0.15)
    plt.close(fig)
    return out_path


def main() -> None:
    repo_root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    default_input = os.path.join(repo_root, "logs", "metrics.csv")
    default_outdir = os.path.join(repo_root, "docs", "figures")

    parser = argparse.ArgumentParser(
        description="Faz 3 deney CSV sonuçlarından 300 DPI Türkçe performans grafikleri üretir."
    )
    parser.add_argument(
        "--input",
        default=default_input,
        help="Girdi CSV dosyası (varsayılan: logs/metrics.csv)",
    )
    parser.add_argument(
        "--outdir",
        default=default_outdir,
        help="Çıktı grafik dizini (varsayılan: docs/figures)",
    )
    args = parser.parse_args()

    _configure_style()
    rows = _load_metrics(args.input)
    os.makedirs(args.outdir, exist_ok=True)

    outputs = [
        _plot_throughput(rows, args.outdir),
        _plot_wait_block(rows, args.outdir),
        _plot_deadlocks(rows, args.outdir),
        _plot_cpu(rows, args.outdir),
    ]
    for path in outputs:
        print(f"Grafik üretildi: {path}")


if __name__ == "__main__":
    main()
