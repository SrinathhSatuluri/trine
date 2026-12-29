"""Draws every crash as a dot, one panel per protocol, from `trine compare --csv`."""

import argparse
import csv

import matplotlib.pyplot as plt

PANELS = [
    ("primary", "Primary has it"),
    ("quorum", "Two servers have it"),
    ("quorum+longest", "Two have it, longest log takes over"),
]
PAPER, INK, MUTED, SAFE, LOST = "#f7f6f1", "#1f2328", "#6b7078", "#9aa3ad", "#d92d20"


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("csv")
    parser.add_argument("output")
    args = parser.parse_args()

    with open(args.csv, newline="") as file:
        rows = list(csv.DictReader(file))

    plt.rcParams.update({"font.family": "serif", "mathtext.fontset": "cm"})
    figure = plt.figure(figsize=(15, 5.6), facecolor=PAPER)
    for position, (protocol, title) in enumerate(PANELS, start=1):
        runs = [row for row in rows if row["protocol"] == protocol]
        lost = [int(row["saved"]) > int(row["recovered"]) for row in runs]
        axes = figure.add_subplot(1, 3, position, projection="3d", facecolor=PAPER)
        for failed, color, size, alpha in ((False, SAFE, 9, 0.45), (True, LOST, 26, 0.95)):
            group = [row for row, bad in zip(runs, lost) if bad == failed]
            axes.scatter(
                [float(row["max_delay"]) for row in group],
                [100 * float(row["drop_rate"]) for row in group],
                [int(row["write_interval"]) for row in group],
                c=color, s=size, alpha=alpha, linewidths=0, depthshade=False,
            )
        axes.set(xlim=(0, 40), ylim=(0, 60), zlim=(40, 0))
        axes.set_xlabel("network delay (ticks)", color=MUTED)
        axes.set_ylabel("messages dropped (%)", color=MUTED)
        axes.set_zlabel("ticks between writes", color=MUTED)
        axes.tick_params(colors=MUTED, labelsize=8)
        axes.view_init(elev=22, azim=-58)
        axes.set_box_aspect((1, 1, 1), zoom=0.88)
        for axis in (axes.xaxis, axes.yaxis, axes.zaxis):
            axis.set_pane_color((0.93, 0.94, 0.95, 0.6))
            axis._axinfo["grid"].update(color="#d9dce0", linewidth=0.6)
        axes.text2D(0.5, 1.06, title, transform=axes.transAxes, ha="center", color=INK,
                    fontsize=15)
        axes.text2D(0.5, 0.99, f"{sum(lost)} of {len(runs)} crashes lost saved data",
                    transform=axes.transAxes, ha="center", color=MUTED, fontsize=11)

    dots = [plt.Line2D([], [], marker="o", linestyle="", color=color, markersize=size)
            for color, size in ((SAFE, 5), (LOST, 7))]
    figure.legend(dots, ["everything saved survived", "saved data lost"], loc="lower center",
                  ncols=2, frameon=False, labelcolor=INK, fontsize=11)
    figure.subplots_adjust(left=0.01, right=0.96, top=0.86, bottom=0.1, wspace=0.08)
    figure.savefig(args.output, dpi=130, facecolor=PAPER)


if __name__ == "__main__":
    main()
