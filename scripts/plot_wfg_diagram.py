#!/usr/bin/env python3
"""Bekleme Grafiği (WFG) ve Kaynak Çekişmesi diyagramını üretir.

Varsayılan çıktı: docs/figures/wfg_cycle_diagram.png
"""

import argparse
import os

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib.lines import Line2D
from matplotlib.patches import Circle, FancyArrowPatch, FancyBboxPatch


def _configure_style() -> None:
    plt.rcParams["font.family"] = "sans-serif"
    plt.rcParams["font.sans-serif"] = ["DejaVu Sans"]
    plt.rcParams["axes.unicode_minus"] = False


def _style_panel(ax, title: str, title_color: str) -> None:
    ax.set_xlim(0, 10)
    ax.set_ylim(0, 8)
    ax.set_aspect("equal")
    ax.axis("off")

    card = FancyBboxPatch(
        (0.18, 0.12),
        9.64,
        7.68,
        boxstyle="round,pad=0.06,rounding_size=0.25",
        facecolor="#FAFBFC",
        edgecolor="#CBD5E1",
        linewidth=1.3,
        zorder=0,
    )
    ax.add_patch(card)

    ax.text(
        5.0,
        7.35,
        title,
        ha="center",
        va="center",
        fontsize=13.5,
        fontweight="bold",
        color=title_color,
        zorder=5,
    )


def _add_thread(ax, x: float, y: float, label: str, radius: float = 0.62) -> Circle:
    circle = Circle(
        (x, y),
        radius=radius,
        facecolor="#E3F2FD",
        edgecolor="#1565C0",
        linewidth=2.2,
        zorder=4,
    )
    ax.add_patch(circle)
    ax.text(
        x,
        y,
        label,
        ha="center",
        va="center",
        fontsize=12.5,
        fontweight="bold",
        color="#0D47A1",
        zorder=5,
    )
    return circle


def _add_resource(
    ax, x: float, y: float, label: str, width: float = 1.18, height: float = 1.18
) -> FancyBboxPatch:
    rect = FancyBboxPatch(
        (x - width / 2.0, y - height / 2.0),
        width,
        height,
        boxstyle="round,pad=0.02,rounding_size=0.14",
        facecolor="#FFF8E1",
        edgecolor="#E65100",
        linewidth=2.2,
        zorder=4,
    )
    ax.add_patch(rect)
    ax.text(
        x,
        y,
        label,
        ha="center",
        va="center",
        fontsize=12.5,
        fontweight="bold",
        color="#BF360C",
        zorder=5,
    )
    return rect


def _add_arrow(
    ax,
    patch_a,
    patch_b,
    pos_a: tuple[float, float],
    pos_b: tuple[float, float],
    color: str,
    linestyle: str = "-",
    linewidth: float = 2.4,
    rad: float = 0.0,
) -> None:
    arrow = FancyArrowPatch(
        pos_a,
        pos_b,
        patchA=patch_a,
        patchB=patch_b,
        shrinkA=4,
        shrinkB=5,
        arrowstyle="-|>,head_length=8,head_width=5",
        connectionstyle=f"arc3,rad={rad}",
        color=color,
        linestyle=linestyle,
        linewidth=linewidth,
        mutation_scale=1.25,
        zorder=3,
    )
    ax.add_patch(arrow)


def _draw_left_panel(ax) -> None:
    _style_panel(ax, "Döngüsel Bekleme (Deadlock)", "#B71C1C")

    # Döngüyü çevreleyen yumuşak kırmızı kesikli vurgu çerçevesi
    highlight = FancyBboxPatch(
        (1.36, 1.48),
        7.28,
        5.04,
        boxstyle="round,pad=0.08,rounding_size=0.55",
        facecolor="#FFEBEE",
        alpha=0.38,
        edgecolor="#D32F2F",
        linewidth=1.6,
        linestyle=(0, (5, 4)),
        zorder=1,
    )
    ax.add_patch(highlight)

    p_t0 = (2.2, 5.7)
    p_r1 = (7.8, 5.7)
    p_t1 = (7.8, 2.3)
    p_r0 = (2.2, 2.3)

    t0 = _add_thread(ax, *p_t0, "T0")
    r1 = _add_resource(ax, *p_r1, "R1")
    t1 = _add_thread(ax, *p_t1, "T1")
    r0 = _add_resource(ax, *p_r0, "R0")

    # T0 -> R1 (bekliyor), R1 -> T1 (tutuyor), T1 -> R0 (bekliyor), R0 -> T0 (tutuyor)
    _add_arrow(ax, t0, r1, p_t0, p_r1, color="#C62828", linestyle=(0, (5, 3)), linewidth=2.6)
    _add_arrow(ax, r1, t1, p_r1, p_t1, color="#2E7D32", linestyle="-", linewidth=2.5)
    _add_arrow(ax, t1, r0, p_t1, p_r0, color="#C62828", linestyle=(0, (5, 3)), linewidth=2.6)
    _add_arrow(ax, r0, t0, p_r0, p_t0, color="#2E7D32", linestyle="-", linewidth=2.5)

    wait_label_box = dict(boxstyle="round,pad=0.22", facecolor="#FFFFFF", edgecolor="#EF9A9A", linewidth=0.9)
    hold_label_box = dict(boxstyle="round,pad=0.22", facecolor="#FFFFFF", edgecolor="#A5D6A7", linewidth=0.9)

    ax.text(5.0, 6.26, "bekliyor", ha="center", va="center", fontsize=10.5, fontweight="bold", color="#C62828", bbox=wait_label_box, zorder=6)
    ax.text(8.98, 4.0, "tutuyor", ha="center", va="center", fontsize=10.5, fontweight="bold", color="#2E7D32", bbox=hold_label_box, zorder=6)
    ax.text(5.0, 1.74, "bekliyor", ha="center", va="center", fontsize=10.5, fontweight="bold", color="#C62828", bbox=wait_label_box, zorder=6)
    ax.text(1.02, 4.0, "tutuyor", ha="center", va="center", fontsize=10.5, fontweight="bold", color="#2E7D32", bbox=hold_label_box, zorder=6)

    # Merkez döngü tespit bilgi kutusu
    cycle_box = FancyBboxPatch(
        (2.98, 3.38),
        4.04,
        1.24,
        boxstyle="round,pad=0.06,rounding_size=0.2",
        facecolor="#FFEBEE",
        edgecolor="#C62828",
        linewidth=1.6,
        zorder=4,
    )
    ax.add_patch(cycle_box)
    ax.text(
        5.0,
        4.22,
        "Kapalı Döngü Tespit Edildi",
        ha="center",
        va="center",
        fontsize=10.8,
        fontweight="bold",
        color="#B71C1C",
        zorder=5,
    )
    ax.text(
        5.0,
        3.74,
        "T0 → R1 → T1 → R0 → T0",
        ha="center",
        va="center",
        fontsize=10.2,
        fontweight="bold",
        color="#7F0000",
        zorder=5,
    )

    # Alt açıklama şeridi
    ax.text(
        5.0,
        0.62,
        "Her iki iş parçacığı diğerinin tuttuğu kaynağı bekler (Döngü var)",
        ha="center",
        va="center",
        fontsize=9.6,
        color="#334155",
        style="italic",
        zorder=5,
    )


def _draw_right_panel(ax) -> None:
    _style_panel(ax, "Döngüsüz Bekleme ve Kaynak Çekişmesi", "#E65100")

    p_t0 = (5.0, 6.32)
    p_r0 = (5.0, 4.05)
    p_t1 = (2.35, 1.95)
    p_t2 = (7.65, 1.95)

    # Çekişme vurgusu (R0 etrafında yumuşak kehribar halka)
    contention_ring = Circle(
        p_r0,
        radius=1.02,
        facecolor="#FFF3E0",
        alpha=0.65,
        edgecolor="#FB8C00",
        linewidth=1.4,
        linestyle=(0, (4, 3)),
        zorder=1,
    )
    ax.add_patch(contention_ring)

    t0 = _add_thread(ax, *p_t0, "T0")
    r0 = _add_resource(ax, *p_r0, "R0")
    t1 = _add_thread(ax, *p_t1, "T1")
    t2 = _add_thread(ax, *p_t2, "T2")

    _add_arrow(ax, r0, t0, p_r0, p_t0, color="#2E7D32", linestyle="-", linewidth=2.5)
    _add_arrow(ax, t1, r0, p_t1, p_r0, color="#EF6C00", linestyle=(0, (5, 3)), linewidth=2.6)
    _add_arrow(ax, t2, r0, p_t2, p_r0, color="#EF6C00", linestyle=(0, (5, 3)), linewidth=2.6)

    hold_label_box = dict(boxstyle="round,pad=0.22", facecolor="#FFFFFF", edgecolor="#A5D6A7", linewidth=0.9)
    cont_label_box = dict(boxstyle="round,pad=0.22", facecolor="#FFFFFF", edgecolor="#FFCC80", linewidth=0.9)

    ax.text(6.12, 5.22, "tutuyor", ha="center", va="center", fontsize=10.5, fontweight="bold", color="#2E7D32", bbox=hold_label_box, zorder=6)
    ax.text(2.68, 3.22, "bekliyor", ha="center", va="center", fontsize=10.5, fontweight="bold", color="#E65100", bbox=cont_label_box, zorder=6)
    ax.text(7.32, 3.22, "bekliyor", ha="center", va="center", fontsize=10.5, fontweight="bold", color="#E65100", bbox=cont_label_box, zorder=6)

    # Sağ üst "Döngü Yok" rozeti
    badge = dict(boxstyle="round,pad=0.35", facecolor="#E8F5E9", edgecolor="#2E7D32", linewidth=1.4)
    ax.text(
        8.35,
        6.55,
        "Döngü Yok",
        ha="center",
        va="center",
        fontsize=10.4,
        fontweight="bold",
        color="#1B5E20",
        bbox=badge,
        zorder=6,
    )

    # Alt bilgi kutusu
    info_box = FancyBboxPatch(
        (0.55, 0.30),
        8.90,
        0.78,
        boxstyle="round,pad=0.05,rounding_size=0.14",
        facecolor="#FFF8E1",
        edgecolor="#FB8C00",
        linewidth=1.3,
        zorder=4,
    )
    ax.add_patch(info_box)
    ax.text(
        5.0,
        0.82,
        "Kaynak Çekişmesi: 2 eşzamanlı bekleyen",
        ha="center",
        va="center",
        fontsize=9.1,
        fontweight="bold",
        color="#BF360C",
        zorder=5,
    )
    ax.text(
        5.0,
        0.52,
        "Bekleme ≥ 500 ms → Uzun süreli bloke uyarısı",
        ha="center",
        va="center",
        fontsize=8.8,
        color="#BF360C",
        zorder=5,
    )


def build_diagram(output_path: str) -> None:
    _configure_style()

    fig, (ax_left, ax_right) = plt.subplots(
        1,
        2,
        figsize=(14.5, 6.6),
        gridspec_kw={"wspace": 0.06},
    )
    fig.patch.set_facecolor("#FFFFFF")

    _draw_left_panel(ax_left)
    _draw_right_panel(ax_right)

    fig.suptitle(
        "Bekleme Grafiği (WFG) Analizi: Döngüsel Bekleme ve Kaynak Çekişmesi Karşılaştırması",
        fontsize=15,
        fontweight="bold",
        color="#0F172A",
        y=0.96,
    )

    legend_handles = [
        Line2D(
            [0],
            [0],
            marker="o",
            color="none",
            markerfacecolor="#E3F2FD",
            markeredgecolor="#1565C0",
            markeredgewidth=2.0,
            markersize=12,
            label="İş Parçacığı (T)",
        ),
        Line2D(
            [0],
            [0],
            marker="s",
            color="none",
            markerfacecolor="#FFF8E1",
            markeredgecolor="#E65100",
            markeredgewidth=2.0,
            markersize=11.5,
            label="Paylaşılan Kaynak (R)",
        ),
        Line2D(
            [0],
            [0],
            color="#2E7D32",
            linewidth=2.5,
            linestyle="-",
            label="Sahiplik (tutuyor)",
        ),
        Line2D(
            [0],
            [0],
            color="#C62828",
            linewidth=2.5,
            linestyle=(0, (5, 3)),
            label="Bekleme talebi (bekliyor, döngü)",
        ),
        Line2D(
            [0],
            [0],
            color="#EF6C00",
            linewidth=2.5,
            linestyle=(0, (5, 3)),
            label="Bekleme talebi (bekliyor, çekişme)",
        ),
    ]

    fig.legend(
        handles=legend_handles,
        loc="lower center",
        bbox_to_anchor=(0.5, 0.02),
        ncol=5,
        frameon=True,
        facecolor="#F8FAFC",
        edgecolor="#CBD5E1",
        fontsize=9.6,
        handletextpad=0.6,
        columnspacing=1.5,
        borderpad=0.6,
    )

    fig.subplots_adjust(left=0.02, right=0.98, top=0.89, bottom=0.11, wspace=0.05)

    out_dir = os.path.dirname(os.path.abspath(output_path))
    os.makedirs(out_dir, exist_ok=True)
    fig.savefig(output_path, dpi=300, facecolor="#FFFFFF", bbox_inches="tight", pad_inches=0.18)
    plt.close(fig)


def main() -> None:
    repo_root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    default_output = os.path.join(repo_root, "docs", "figures", "wfg_cycle_diagram.png")

    parser = argparse.ArgumentParser(
        description="Bekleme Grafiği (WFG) ve Kaynak Çekişmesi diyagramını üretir."
    )
    parser.add_argument(
        "--output",
        default=default_output,
        help="Çıktı PNG dosyasının yolu (varsayılan: docs/figures/wfg_cycle_diagram.png)",
    )
    args = parser.parse_args()
    build_diagram(args.output)
    print(f"WFG diyagramı üretildi: {args.output}")


if __name__ == "__main__":
    main()
