import serial
import csv
import sys
import atexit
import threading
from pathlib import Path
from collections import deque

import matplotlib.pyplot as plt
import matplotlib.animation as animation

# ── Config ───────────────────────────────────────────────────────────────────
PORT      = "COM14"  # Change to your Pico's port
BAUD      = 38400
DATA_DIR  = str(Path.home() / "Desktop" / "methanol_logs")
OG_PATH   = f"{DATA_DIR}/monitor_data_"
MAX_FILES = 25

# Shared data (written by serial thread, read by plot thread)
times      = deque()
std_vals1  = deque()
std_vals2  = deque()
mass_vals  = deque()
alert_msgs = []  # list of (x_index, message) tuples
data_lock  = threading.Lock()


# ── Auto-select output file ───────────────────────────────────────────────────
def get_output_path():
    Path(DATA_DIR).mkdir(parents=True, exist_ok=True)
    for i in range(MAX_FILES):
        candidate = f"{OG_PATH}{i}.csv"
        print(f"Checking: {candidate}")
        if not Path(candidate).exists():
            return candidate
    print(f"There are ~{MAX_FILES} files already collected (delete some).")
    sys.exit(1)


# ── Cleanup ───────────────────────────────────────────────────────────────────
def cleanup(f):
    if f and not f.closed:
        f.close()
        print("\nFile closed cleanly.")


# ── Serial reader (background thread) ────────────────────────────────────────
def serial_reader(writer, f):
    alert_line = ""
    try:
        with serial.Serial(PORT, BAUD, timeout=1) as ser:
            while True:
                line = ser.readline().decode("utf-8", errors="ignore").strip()
                if not line:
                    continue

                print(line)

                # Capture alert lines
                if "DETECTED" in line or "PRESENT" in line:
                    alert_line = (
                        line.replace("!!!", "")
                            .replace(">>>", "")
                            .replace("<<<", "")
                            .strip()
                    )
                    continue

                # Parse data lines like:  10s  STD1=601  DELTA1=1   STD2=550  DELTA2=2  MASS=112.3
                if "STD1=" in line and "DELTA1=" in line:
                    try:
                        #added the new values that will appear
                        time_val  = int(line.split("s")[0].strip())
                        std_val1 = int(line.split("STD1=")[1].split("\t")[0].strip())
                        std_val2 = int(line.split("STD2=")[1].split("\t")[0].strip()) 
                        delta_val1 = line.split("DELTA1=")[1].split("\t")[0].strip()
                        delta_val2 = line.split("DELTA2=")[1].split("\t")[0].strip()
                        mass_val = float(line.split("MASS=")[1].strip())

                        writer.writerow([time_val, std_val1, delta_val1, std_val2, delta_val2, mass_val, alert_line]) #extended the writer to have the new values
                        f.flush()

                        with data_lock:
                            times.append(time_val)
                            std_vals1.append(std_val1)
                            std_vals2.append(std_val2)
                            mass_vals.append(mass_val)
                            if alert_line:
                                alert_msgs.append((len(times) - 1, alert_line))

                        alert_line = ""
                    except Exception as e:
                        print(f"Parse error: {e}")

    except serial.SerialException as e:
        print(f"Serial error: {e}")


# ── Live graph (main thread) ──────────────────────────────────────────────────
# def build_graph():
#     fig, ax = plt.subplots(figsize=(13, 5))
#     fig.patch.set_facecolor("#0d0d0d")
#     ax.set_facecolor("#111111")

#     fig.suptitle(
#         "Methanol Sensor  —  STD Live Monitor",
#         fontsize=13, fontweight="bold",
#         color="#e0e0e0", fontfamily="monospace"
#     )
#     ax.set_xlabel("Time (s)", color="#888888", fontfamily="monospace")
#     ax.set_ylabel("STD Value", color="#888888", fontfamily="monospace")
#     ax.tick_params(colors="#666666")
#     for spine in ax.spines.values():
#         spine.set_edgecolor("#2a2a2a")
#     ax.grid(True, color="#1c1c1c", linewidth=0.8, linestyle="--")

#     line,  = ax.plot([], [], color="#00e5ff", linewidth=1.8, solid_capstyle="round", zorder=3)
#     dot,   = ax.plot([], [], "o", color="#ffffff", markersize=5, zorder=4)
#     fills  = []
#     vlines = []
#     status = ax.text(
#         0.01, 0.97, "● WAITING FOR DATA",
#         transform=ax.transAxes, color="#444444",
#         fontsize=8, fontfamily="monospace", va="top"
#     )

#     def animate(_):
#         with data_lock:
#             xs     = list(times)
#             ys     = list(std_vals1)
#             alerts = list(alert_msgs)

#         if len(xs) < 1:
#             return

#         line.set_data(xs, ys)
#         dot.set_data([xs[-1]], [ys[-1]])

#         ax.set_xlim(xs[0], max(xs[-1], xs[0] + 10))

#         y_min, y_max = min(ys), max(ys)
#         margin = max((y_max - y_min) * 0.18, 8)
#         ax.set_ylim(y_min - margin, y_max + margin)

#         for fc in fills:
#             try:
#                 fc.remove()
#             except Exception:
#                 pass
#         fills.clear()
#         fills.append(ax.fill_between(xs, ys, y_min - margin, alpha=0.10, color="#00e5ff", zorder=2))

#         existing = len(vlines)
#         for idx, msg in alerts[existing:]:
#             if idx < len(xs):
#                 vlines.append(ax.axvline(x=xs[idx], color="#ff4444", linewidth=1.2, linestyle="--", alpha=0.8, zorder=5))
#                 ax.text(xs[idx], y_max + margin * 0.5, "⚠", color="#ff4444", fontsize=8, ha="center", fontfamily="monospace")

#         status.set_text(f"● LIVE   pts={len(xs)}   last STD={ys[-1]}")
#         status.set_color("#00e5ff")
#         fig.canvas.draw_idle()

#     ani = animation.FuncAnimation(fig, animate, interval=500, cache_frame_data=False)  # noqa: F841

#     plt.tight_layout()
#     plt.show()


# copy of build_graph such that i can mess with it
# ── Live graph (main thread) ──────────────────────────────────────────────────
def build_graph2():
    fig, ax = plt.subplots(nrows=3,ncols=1, figsize=(13, 10))
    fig.patch.set_facecolor("#0d0d0d")
    ax[0].set_facecolor("#111111") # may need to triple this
    ax[1].set_facecolor("#111111")
    ax[2].set_facecolor("#111111")

    fig.suptitle(
        "Methanol Sensor  —  STD Live Monitor",
        fontsize=13, fontweight="bold",
        color="#e0e0e0", fontfamily="monospace"
    )

    ax[0].set_title("Capacitive Sensor vs. Time",
                    color="#e0e0e0", fontfamily="monospace")
    ax[1].set_title("Conductive Sensor vs. Time",
                    color="#e0e0e0", fontfamily="monospace")
    ax[2].set_title("Mass(g) vs. Time",
                    color="#e0e0e0", fontfamily="monospace")
    
    # x-labels
    ax[0].set_xlabel("Time (s)", color="#888888", fontfamily="monospace")
    ax[1].set_xlabel("Time (s)", color="#888888", fontfamily="monospace")
    ax[2].set_xlabel("Time (s)", color="#888888", fontfamily="monospace")
    # y-labels
    ax[0].set_ylabel("STD Value", color="#888888", fontfamily="monospace")
    ax[1].set_ylabel("STD Value", color="#888888", fontfamily="monospace")
    ax[2].set_ylabel("Mass(g)", color="#888888", fontfamily="monospace")

    # can probably be left alone but may need to triple it 
    ax[0].tick_params(colors="#666666")
    ax[1].tick_params(colors="#666666")
    ax[2].tick_params(colors="#666666")

    for spine in ax[0].spines.values():
        spine.set_edgecolor("#2a2a2a")
    for spine in ax[1].spines.values():
        spine.set_edgecolor("#2a2a2a")
    for spine in ax[2].spines.values():
        spine.set_edgecolor("#2a2a2a")

    ax[0].grid(True, color="#1c1c1c", linewidth=0.8, linestyle="--")
    ax[1].grid(True, color="#1c1c1c", linewidth=0.8, linestyle="--")
    ax[2].grid(True, color="#1c1c1c", linewidth=0.8, linestyle="--")

    # individual vars for each subplot
    line1,  = ax[0].plot([], [], color="#00e5ff", linewidth=1.8, solid_capstyle="round", zorder=3)
    line2,  = ax[1].plot([], [], color="#00e5ff", linewidth=1.8, solid_capstyle="round", zorder=3)
    line3,  = ax[2].plot([], [], color="#00e5ff", linewidth=1.8, solid_capstyle="round", zorder=3)
    
    dot1,   = ax[0].plot([], [], "o", color="#ffffff", markersize=5, zorder=4)
    dot2,   = ax[1].plot([], [], "o", color="#ffffff", markersize=5, zorder=4)
    dot3,   = ax[2].plot([], [], "o", color="#ffffff", markersize=5, zorder=4)

    # tripled it so that each subgraph gets one 
    fills1  = []
    fills2  = []
    fills3  = []

    vlines1 = []
    vlines2 = []
    vlines3 = []
    
    # may need to make one for each subplot
    status1 = ax[0].text(
        0.01, 0.97, "● WAITING FOR DATA",
        transform=ax[0].transAxes, color="#444444",
        fontsize=8, fontfamily="monospace", va="top"
    )
    status2 = ax[1].text(
        0.01, 0.97, "● WAITING FOR DATA",
        transform=ax[1].transAxes, color="#444444",
        fontsize=8, fontfamily="monospace", va="top"
    )
    status3 = ax[2].text(
        0.01, 0.97, "● WAITING FOR DATA",
        transform=ax[2].transAxes, color="#444444",
        fontsize=8, fontfamily="monospace", va="top"
    )

    def animate(_):
        with data_lock:
            xs     = list(times)        # x-axis values for all graphs
            ys1    = list(std_vals1)    # y-axis values for subplot 1
            ys2    = list(std_vals2)    # y-axis values for subplot 2
            ys3    = list(mass_vals)    # y-axis values for subplot 3
            alerts = list(alert_msgs)   # alerts for changes in methanol

        if len(xs) < 1:
            return

        # line data and dot data
        line1.set_data(xs, ys1)
        line2.set_data(xs, ys2)
        line3.set_data(xs, ys3)

        dot1.set_data([xs[-1]], [ys1[-1]])
        dot2.set_data([xs[-1]], [ys2[-1]])
        dot3.set_data([xs[-1]], [ys3[-1]])

        # set xlim
        ax[0].set_xlim(xs[0], max(xs[-1], xs[0] + 10))
        ax[1].set_xlim(xs[0], max(xs[-1], xs[0] + 10))
        ax[2].set_xlim(xs[0], max(xs[-1], xs[0] + 10))

        y1_min, y1_max = min(ys1), max(ys1)
        y2_min, y2_max = min(ys2), max(ys2)
        y3_min, y3_max = min(ys3), max(ys3)

        margin1 = max((y1_max - y1_min) * 0.18, 8)
        margin2 = max((y2_max - y2_min) * 0.18, 8)
        margin3 = max((y3_max - y3_min) * 0.18, 8)

        ax[0].set_ylim(y1_min - margin1, y1_max + margin1)
        ax[1].set_ylim(y2_min - margin2, y2_max + margin2)
        ax[2].set_ylim(y3_min - margin3, y3_max + margin3)

        for fc in fills1:
            try:
                fc.remove()
            except Exception:
                pass
                
        for fc in fills2:
            try:
                fc.remove()
            except Exception:
                pass
                
        for fc in fills3:
            try:
                fc.remove()
            except Exception:
                pass

        fills1.clear()
        fills2.clear()
        fills3.clear()

        fills1.append(ax[0].fill_between(xs, ys1, y1_min - margin1, alpha=0.10, color="#00e5ff", zorder=2))
        fills2.append(ax[1].fill_between(xs, ys2, y2_min - margin2, alpha=0.10, color="#00e5ff", zorder=2))
        fills3.append(ax[2].fill_between(xs, ys3, y3_min - margin3, alpha=0.10, color="#00e5ff", zorder=2))


        existing1 = len(vlines1)
        existing2 = len(vlines2)
        existing3 = len(vlines3)

        for idx, msg in alerts[existing1:]:
            if idx < len(xs):
                vlines1.append(ax[0].axvline(x=xs[idx], color="#ff4444", linewidth=1.2, linestyle="--", alpha=0.8, zorder=5))
                ax[0].text(xs[idx], y1_max + margin1 * 0.5, "⚠", color="#ff4444", fontsize=8, ha="center", fontfamily="monospace")
        
        for idx, msg in alerts[existing2:]:
            if idx < len(xs):
                vlines2.append(ax[1].axvline(x=xs[idx], color="#ff4444", linewidth=1.2, linestyle="--", alpha=0.8, zorder=5))
                ax[1].text(xs[idx], y2_max + margin2 * 0.5, "⚠", color="#ff4444", fontsize=8, ha="center", fontfamily="monospace")
        
        for idx, msg in alerts[existing3:]:
            if idx < len(xs):
                vlines3.append(ax[2].axvline(x=xs[idx], color="#ff4444", linewidth=1.2, linestyle="--", alpha=0.8, zorder=5))
                ax[2].text(xs[idx], y3_max + margin3 * 0.5, "⚠", color="#ff4444", fontsize=8, ha="center", fontfamily="monospace")

        status1.set_text(f"● LIVE   pts={len(xs)}   last STD={ys1[-1]}")
        status1.set_color("#00e5ff")

        status2.set_text(f"● LIVE   pts={len(xs)}   last STD={ys2[-1]}")
        status2.set_color("#00e5ff")

        status3.set_text(f"● LIVE   pts={len(xs)}   last STD={ys3[-1]}")
        status3.set_color("#00e5ff")
        fig.canvas.draw_idle()

    ani = animation.FuncAnimation(fig, animate, interval=500, cache_frame_data=False)  # noqa: F841

    plt.tight_layout()
    plt.show()

# ── Main ──────────────────────────────────────────────────────────────────────
def main():
    my_path = get_output_path()

    f = open(my_path, "w", newline="")
    writer = csv.writer(f)
    atexit.register(cleanup, f)
    writer.writerow(["Time", "STD1", "DELTA1", "STD2", "DELTA2", "MASS", "Alert"])
    print(f"Logging to {my_path} ... Close the graph window or Ctrl+C to stop.\n")

    t = threading.Thread(target=serial_reader, args=(writer, f), daemon=True)
    t.start()

    # CONSIDDER USING THREADS TO GENERATE THE GRAPH AND THEREFORE, CAN USE TWO THREADS FOR TWO DIFFERENT GRAPHS
    # OTHERWISE REASSESS THE build_graph() FUNCTION SO THAT IT HAS MULTIPLE AXIS.
    build_graph2()


if __name__ == "__main__":
    main()
