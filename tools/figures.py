"""Figures of the README, from the stored results and from runs on development seeds."""

import json

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt
from lfeval import ROOT, run

NEW, OLD, INK, GREY = "#0068a8", "#b84a00", "#15181b", "#c2c9cf"
OUT = ROOT / "docs/figures"
plt.rcParams.update({"font.size": 11, "axes.spines.top": False, "axes.spines.right": False, "svg.hashsalt": "x"})


def completion() -> None:
    table = json.loads((ROOT / "results/heldout_2.json").read_text())["table"]
    names = {"none": "no fault", "gaps": "gaps in the line", "noise": "noise", "drift": "drifting sensors", "dirt": "dirt",
             "dropouts": "missing samples", "jitter": "busy main loop", "push": "push off the line", "stuck_on": "sensor stuck on",
             "stuck_off": "sensor dead"}  # fmt: skip
    fig, ax = plt.subplots(figsize=(8.6, 4.8), layout="constrained")
    for i, t in enumerate(names):
        a, b = (100 * table[c][t]["course"]["completion"] for c in ("new", "left"))
        ax.plot([b, a], [i, i], color=GREY, lw=2, zorder=1)
        ax.scatter([a], [i], color=NEW, s=70, zorder=2, label="new firmware" if not i else None)
        ax.scatter([b], [i], color=OLD, s=70, marker="s", zorder=2, label="sketch from 2023" if not i else None)
        ax.text(a + 2.2, i, f"{a:.0f}", va="center", color=NEW)
        ax.text(b - 2.2, i, f"{b:.0f}", va="center", ha="right", color=OLD)
    ax.set_yticks(range(len(names)), names.values())
    ax.invert_yaxis()
    ax.set_xlim(-6, 108)
    ax.set_xlabel("tracks completed, % of 200 simulated runs each")
    ax.grid(axis="x", color="#e6eaed")
    ax.set_axisbelow(True)
    ax.legend(loc="lower right", bbox_to_anchor=(1, 1), ncols=2, frameon=False)
    ax.set_title("Tracks that fit the route of the old sketch", loc="left", fontsize=12)
    fig.savefig(OUT / "completion.png", dpi=150)


def track(ax, runs, title: str) -> None:
    for a in runs[0]["ink"]:
        ax.plot([a[0], a[2]], [a[1], a[3]], color=GREY, lw=5, solid_capstyle="butt", zorder=1)
    for r, colour, style in zip(runs, (NEW, OLD), ("-", (0, (3, 1.5)))):
        ax.plot([s[1] for s in r["trace"]], [s[2] for s in r["trace"]], color=colour, lw=1.8, ls=style, zorder=3)
        ax.plot(r["trace"][-1][1], r["trace"][-1][2], "o" if r["completed"] else "X", color=colour, ms=9, zorder=4)
    box = [f(a[k] for a in runs[0]["ink"]) for f, k in ((min, 0), (max, 2), (min, 1), (max, 3))]
    ax.set_xlim(min(box[0], *[a[2] for a in runs[0]["ink"]]) - 0.35, max(box[1], *[a[0] for a in runs[0]["ink"]]) + 0.35)
    ax.set_ylim(min(box[2], *[a[3] for a in runs[0]["ink"]]) - 0.35, max(box[3], *[a[1] for a in runs[0]["ink"]]) + 0.35)
    ax.set_aspect("equal")
    ax.set_title(title, loc="left", fontsize=11)
    ax.set_xlabel("m")


def paths() -> None:
    one = lambda c, f, t, n: run(c, f, t, (n, n + 1), ["--trace"])[0]  # noqa: E731
    fig, ax = plt.subplots(1, 2, figsize=(11, 4.9), layout="constrained")
    n = next(s for s in range(1, 200) if (r := one("left", "course", "none", s))["progress"] < 0.75 and r["progress"] > 0.4)
    track(ax[0], [one("new", "course", "none", n), one("left", "course", "none", n)], f"No fault, course track {n}")
    n = next(s for s in range(1, 200) if one("new", "curves", "stuck_on", s)["fault"] == "sensor_stuck" and one("left", "curves", "stuck_on", s)["progress"] < 0.9)
    track(ax[1], [one("new", "curves", "stuck_on", n), one("left", "curves", "stuck_on", n)], f"One sensor stuck on, curves {n}")
    ax[0].plot([], [], color=NEW, label="new firmware")
    ax[0].plot([], [], color=OLD, ls=(0, (3, 1.5)), label="sketch from 2023")
    ax[0].plot([], [], "o", color=INK, label="completed")
    ax[0].plot([], [], "X", color=INK, label="ended before the goal")
    fig.legend(*ax[0].get_legend_handles_labels(), loc="outside lower center", ncols=4, frameon=False)
    fig.savefig(OUT / "paths.png", dpi=150)


if __name__ == "__main__":
    OUT.mkdir(parents=True, exist_ok=True)
    completion()
    paths()
