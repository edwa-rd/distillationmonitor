import serial
import csv
import sys
import atexit
import threading
from pathlib import Path
from collections import deque

import matplotlib.pyplot as plt
import matplotlib.animation as animation

# Config
PORT      = "COM14"  # Change to your Pico's port
BAUD      = 38400
DATA_DIR  = str(Path.home() / "Desktop" / "methanol_logs")
OG_PATH   = f"{DATA_DIR}/monitor_data_"
MAX_FILES = 25

# Shared data (written by serial thread, read by plot thread)
times           = deque()
std_vals1       = deque()
std_vals2       = deque()
mass_vals       = deque()
temp_vals       = deque()
temp_in_vals    = deque()
flow_vals       = deque()
alert_msgs = []  # list of (x_index, message) tuples
data_lock  = threading.Lock()


# Auto-select output file
def get_output_path():
    Path(DATA_DIR).mkdir(parents=True, exist_ok=True)
    for i in range(MAX_FILES):
        candidate = f"{OG_PATH}{i}.csv"
        print(f"Checking: {candidate}")
        if not Path(candidate).exists():
            return candidate
    print(f"There are ~{MAX_FILES} files already collected (delete some).")
    sys.exit(1)


# Cleanup
def cleanup(f):
    if f and not f.closed:
        f.close()
        print("\nFile closed cleanly.")


# Serial reader (background thread)
def serial_reader(writer, f):
    alert_line = ""
    try:
        with serial.Serial(PORT, BAUD, timeout=1) as ser:
            while True:
                line = ser.readline().decode("utf-8", errors="ignore").strip()
                if not line:
                    continue

                print(line)

                # # Capture alert lines
                # if "DETECTED" in line or "PRESENT" in line:
                #     alert_line = (
                #         line.replace("!!!", "")
                #             .replace(">>>", "")
                #             .replace("<<<", "")
                #             .strip()
                #     )
                #     continue

                # Parse data lines like:  10s  STD1=601  DELTA1=1   STD2=550  DELTA2=2  MASS=112.3
                if "STD1=" in line and "DELTA1=" in line:
                    try:
                        #added the new values that will appear
                        time_val  = int(line.split("s")[0].strip())
                        std_val1 = int(line.split("STD1=")[1].split("\t")[0].strip())
                        std_val2 = int(line.split("STD2=")[1].split("\t")[0].strip())
                        delta_val1 = line.split("DELTA1=")[1].split("\t")[0].strip()
                        delta_val2 = line.split("DELTA2=")[1].split("\t")[0].strip()
                        mass_val = float(line.split("MASS=")[1].split("\t")[0].strip())
                        temp_val = float(line.split("TEMP=")[1].split("\t")[0].strip())
                        temp_in_val = float(line.split("TEMP_IN=")[1].split("\t")[0].strip())
                        flow_val = float(line.split("FLOW_COUNTS=")[1].strip())

                        # remove outliers for conductive sensor (std2)
                        if std_val2 > 2e5:
                            std_val2 = std_vals2[-1]
                            print("outlier detected\n")


                        writer.writerow([time_val, std_val1, delta_val1, std_val2, delta_val2, mass_val, temp_val, temp_in_val, flow_val]) #extended the writer to have the new values
                        f.flush()

                        with data_lock:
                            times.append(time_val)
                            std_vals1.append(std_val1)
                            std_vals2.append(std_val2)
                            mass_vals.append(mass_val)
                            temp_vals.append(temp_val)
                            temp_in_vals.append(temp_in_val)
                            flow_vals.append(flow_val)

                    except Exception as e:
                        print(f"Parse error: {e}")

    except serial.SerialException as e:
        print(f"Serial error: {e}")

# copy of build_graph such that i can mess with it
# Live graph (main thread)
def build_graph2():
    fig, ax = plt.subplots(nrows=3,ncols=2, figsize=(15, 7))
    fig.patch.set_facecolor("#0d0d0d")
    ax[0,0].set_facecolor("#111111") # may need to triple this
    ax[1,0].set_facecolor("#111111")
    ax[2,0].set_facecolor("#111111")
    ax[0,1].set_facecolor("#111111")
    ax[1,1].set_facecolor("#111111")
    ax[2,1].set_facecolor("#111111")
    

    fig.suptitle(
        "Methanol Sensor - STD Live Monitor",
        fontsize=13, fontweight="bold",
        color="#e0e0e0", fontfamily="monospace"
    )

    ax[0,0].set_title("Capacitive Sensor vs. Time",
                    color="#e0e0e0", fontfamily="monospace")
    ax[1,0].set_title("Conductive Sensor vs. Time",
                    color="#e0e0e0", fontfamily="monospace")
    ax[2,0].set_title("Mass(g) vs. Time",
                    color="#e0e0e0", fontfamily="monospace")
    ax[0,1].set_title("Temp(deg. C) vs. Time",
                    color="#e0e0e0", fontfamily="monospace")
    ax[1,1].set_title("Temp_in(deg. C) vs. Time",
                    color="#e0e0e0", fontfamily="monospace")
    ax[2,1].set_title("Flow vs. Time",
                    color="#e0e0e0", fontfamily="monospace")
    
    # x-labels
    ax[0,0].set_xlabel("Time (s)", color="#888888", fontfamily="monospace")
    ax[1,0].set_xlabel("Time (s)", color="#888888", fontfamily="monospace")
    ax[2,0].set_xlabel("Time (s)", color="#888888", fontfamily="monospace")
    ax[0,1].set_xlabel("Time (s)", color="#888888", fontfamily="monospace")
    ax[1,1].set_xlabel("Time (s)", color="#888888", fontfamily="monospace")
    ax[2,1].set_xlabel("Time (s)", color="#888888", fontfamily="monospace")
    # y-labels
    ax[0,0].set_ylabel("STD Value", color="#888888", fontfamily="monospace")
    ax[1,0].set_ylabel("STD Value", color="#888888", fontfamily="monospace")
    ax[2,0].set_ylabel("Mass(g)", color="#888888", fontfamily="monospace")
    ax[0,1].set_ylabel("Temp(deg. C)", color="#888888", fontfamily="monospace")
    ax[1,1].set_ylabel("Temp_in(deg. C)", color="#888888", fontfamily="monospace")
    ax[2,1].set_ylabel("Flow", color="#888888", fontfamily="monospace")

    # one for each subgraph 
    ax[0,0].tick_params(colors="#666666")
    ax[1,0].tick_params(colors="#666666")
    ax[2,0].tick_params(colors="#666666")
    ax[0,1].tick_params(colors="#666666")
    ax[1,1].tick_params(colors="#666666")
    ax[2,1].tick_params(colors="#666666")

    for spine in ax[0,0].spines.values():
        spine.set_edgecolor("#2a2a2a")
    for spine in ax[1,0].spines.values():
        spine.set_edgecolor("#2a2a2a")
    for spine in ax[2,0].spines.values():
        spine.set_edgecolor("#2a2a2a")
    for spine in ax[0,1].spines.values():
        spine.set_edgecolor("#2a2a2a")
    for spine in ax[1,1].spines.values():
        spine.set_edgecolor("#2a2a2a")
    for spine in ax[2,1].spines.values():
        spine.set_edgecolor("#2a2a2a")

    ax[0,0].grid(True, color="#1c1c1c", linewidth=0.8, linestyle="--")
    ax[1,0].grid(True, color="#1c1c1c", linewidth=0.8, linestyle="--")
    ax[2,0].grid(True, color="#1c1c1c", linewidth=0.8, linestyle="--")
    ax[0,1].grid(True, color="#1c1c1c", linewidth=0.8, linestyle="--")
    ax[1,1].grid(True, color="#1c1c1c", linewidth=0.8, linestyle="--")
    ax[2,1].grid(True, color="#1c1c1c", linewidth=0.8, linestyle="--")



    # individual vars for each subplot
    line1,  = ax[0,0].plot([], [], color="#00e5ff", linewidth=1.8, solid_capstyle="round", zorder=3)
    line2,  = ax[1,0].plot([], [], color="#00e5ff", linewidth=1.8, solid_capstyle="round", zorder=3)
    line3,  = ax[2,0].plot([], [], color="#00e5ff", linewidth=1.8, solid_capstyle="round", zorder=3)
    line4,  = ax[0,1].plot([], [], color="#00e5ff", linewidth=1.8, solid_capstyle="round", zorder=3)
    line5,  = ax[1,1].plot([], [], color="#00e5ff", linewidth=1.8, solid_capstyle="round", zorder=3)
    line6,  = ax[2,1].plot([], [], color="#00e5ff", linewidth=1.8, solid_capstyle="round", zorder=3)
    
    dot1,   = ax[0,0].plot([], [], "o", color="#ffffff", markersize=5, zorder=4)
    dot2,   = ax[1,0].plot([], [], "o", color="#ffffff", markersize=5, zorder=4)
    dot3,   = ax[2,0].plot([], [], "o", color="#ffffff", markersize=5, zorder=4)
    dot4,   = ax[0,1].plot([], [], "o", color="#ffffff", markersize=5, zorder=4)
    dot5,   = ax[1,1].plot([], [], "o", color="#ffffff", markersize=5, zorder=4)
    dot6,   = ax[2,1].plot([], [], "o", color="#ffffff", markersize=5, zorder=4)

    # each subgraph gets one 
    fills1  = []
    fills2  = []
    fills3  = []
    fills4  = []
    fills5  = []
    fills6  = []

    # vlines1 = []
    # vlines2 = []
    # vlines3 = []
    # vlines4 = []
    # vlines5 = []
    # vlines6 = []
    
    # may need to make one for each subplot
    status1 = ax[0,0].text(
        0.01, 0.97, "WAITING FOR DATA",
        transform=ax[0,0].transAxes, color="#444444",
        fontsize=8, fontfamily="monospace", va="top"
    )
    status2 = ax[1,0].text(
        0.01, 0.97, "WAITING FOR DATA",
        transform=ax[1,0].transAxes, color="#444444",
        fontsize=8, fontfamily="monospace", va="top"
    )
    status3 = ax[2,0].text(
        0.01, 0.97, "WAITING FOR DATA",
        transform=ax[2,0].transAxes, color="#444444",
        fontsize=8, fontfamily="monospace", va="top"
    )
    status4 = ax[0,1].text(
        0.01, 0.97, "WAITING FOR DATA",
        transform=ax[0,1].transAxes, color="#444444",
        fontsize=8, fontfamily="monospace", va="top"
    )
    status5 = ax[1,1].text(
        0.01, 0.97, "WAITING FOR DATA",
        transform=ax[1,1].transAxes, color="#444444",
        fontsize=8, fontfamily="monospace", va="top"
    )
    status6 = ax[2,1].text(
        0.01, 0.97, "WAITING FOR DATA",
        transform=ax[2,1].transAxes, color="#444444",
        fontsize=8, fontfamily="monospace", va="top"
    )

    def animate(_):
        with data_lock:
            xs     = list(times)        # x-axis values for all graphs
            ys1    = list(std_vals1)    # y-axis values for subplot 1
            ys2    = list(std_vals2)    # y-axis values for subplot 2
            ys3    = list(mass_vals)    # y-axis values for subplot 3
            ys4    = list(temp_vals)    # y-axis values for subplot 4
            ys5    = list(temp_in_vals) # y-axis values for subplot 5
            ys6    = list(flow_vals)    # y-axis values for subplot 6
            alerts = list(alert_msgs)   # alerts for changes in methanol

        if len(xs) < 1:
            return

        # line data and dot data
        line1.set_data(xs, ys1)
        line2.set_data(xs, ys2)
        line3.set_data(xs, ys3)
        line4.set_data(xs, ys4)
        line5.set_data(xs, ys5)
        line6.set_data(xs, ys6)

        dot1.set_data([xs[-1]], [ys1[-1]])
        dot2.set_data([xs[-1]], [ys2[-1]])
        dot3.set_data([xs[-1]], [ys3[-1]])
        dot4.set_data([xs[-1]], [ys4[-1]])
        dot5.set_data([xs[-1]], [ys5[-1]])
        dot6.set_data([xs[-1]], [ys6[-1]])

        # set xlim
        ax[0,0].set_xlim(xs[0], max(xs[-1], xs[0] + 10))
        ax[1,0].set_xlim(xs[0], max(xs[-1], xs[0] + 10))
        ax[2,0].set_xlim(xs[0], max(xs[-1], xs[0] + 10))
        ax[0,1].set_xlim(xs[0], max(xs[-1], xs[0] + 10))
        ax[1,1].set_xlim(xs[0], max(xs[-1], xs[0] + 10))
        ax[2,1].set_xlim(xs[0], max(xs[-1], xs[0] + 10))

        y1_min, y1_max = min(ys1), max(ys1)
        y2_min, y2_max = min(ys2), max(ys2)
        y3_min, y3_max = min(ys3), max(ys3)
        y4_min, y4_max = min(ys4), max(ys4)
        y5_min, y5_max = min(ys5), max(ys5)
        y6_min, y6_max = min(ys6), max(ys6)

        margin1 = max((y1_max - y1_min) * 0.18, 8)
        margin2 = max((y2_max - y2_min) * 0.18, 8)
        margin3 = max((y3_max - y3_min) * 0.18, 8)
        margin4 = max((y4_max - y4_min) * 0.18, 8)
        margin5 = max((y5_max - y5_min) * 0.18, 8)
        margin6 = max((y6_max - y6_min) * 0.18, 8)

        ax[0,0].set_ylim(y1_min - margin1, y1_max + margin1)
        ax[1,0].set_ylim(y2_min - margin2, y2_max + margin2)
        ax[2,0].set_ylim(y3_min - margin3, y3_max + margin3)
        ax[0,1].set_ylim(y4_min - margin4, y4_max + margin4)
        ax[1,1].set_ylim(y5_min - margin5, y5_max + margin5)
        ax[2,1].set_ylim(y6_min - margin6, y6_max + margin6)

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
        
        for fc in fills4:
            try:
                fc.remove()
            except Exception:
                pass

        for fc in fills5:
            try:
                fc.remove()
            except Exception:
                pass

        for fc in fills6:
            try:
                fc.remove()
            except Exception:
                pass

        fills1.clear()
        fills2.clear()
        fills3.clear()
        fills4.clear()
        fills5.clear()
        fills6.clear()

        fills1.append(ax[0,0].fill_between(xs, ys1, y1_min - margin1, alpha=0.10, color="#00e5ff", zorder=2))
        fills2.append(ax[1,0].fill_between(xs, ys2, y2_min - margin2, alpha=0.10, color="#00e5ff", zorder=2))
        fills3.append(ax[2,0].fill_between(xs, ys3, y3_min - margin3, alpha=0.10, color="#00e5ff", zorder=2))
        fills4.append(ax[0,1].fill_between(xs, ys4, y4_min - margin4, alpha=0.10, color="#00e5ff", zorder=2))
        fills5.append(ax[1,1].fill_between(xs, ys5, y5_min - margin5, alpha=0.10, color="#00e5ff", zorder=2))
        fills6.append(ax[2,1].fill_between(xs, ys6, y6_min - margin6, alpha=0.10, color="#00e5ff", zorder=2))

        # existing1 = len(vlines1)
        # existing2 = len(vlines2)
        # existing3 = len(vlines3)
        # existing4 = len(vlines4)
        # existing5 = len(vlines5)
        # existing6 = len(vlines6)


        # for idx, msg in alerts[existing1:]:
        #     if idx < len(xs):
        #         vlines1.append(ax[0,0].axvline(x=xs[idx], color="#ff4444", linewidth=1.2, linestyle="--", alpha=0.8, zorder=5))
        #         ax[0,0].text(xs[idx], y1_max + margin1 * 0.5, "...", color="#ff4444", fontsize=8, ha="center", fontfamily="monospace")
        
        # for idx, msg in alerts[existing2:]:
        #     if idx < len(xs):
        #         vlines2.append(ax[1,0].axvline(x=xs[idx], color="#ff4444", linewidth=1.2, linestyle="--", alpha=0.8, zorder=5))
        #         ax[1,0].text(xs[idx], y2_max + margin2 * 0.5, "...", color="#ff4444", fontsize=8, ha="center", fontfamily="monospace")
        
        # for idx, msg in alerts[existing3:]:
        #     if idx < len(xs):
        #         vlines3.append(ax[2,0].axvline(x=xs[idx], color="#ff4444", linewidth=1.2, linestyle="--", alpha=0.8, zorder=5))
        #         ax[2,0].text(xs[idx], y3_max + margin3 * 0.5, "...", color="#ff4444", fontsize=8, ha="center", fontfamily="monospace")

        # for idx, msg in alerts[existing4:]:
        #     if idx < len(xs):
        #         vlines4.append(ax[0,1].axvline(x=xs[idx], color="#ff4444", linewidth=1.2, linestyle="--", alpha=0.8, zorder=5))
        #         ax[0,1].text(xs[idx], y4_max + margin4 * 0.5, "...", color="#ff4444", fontsize=8, ha="center", fontfamily="monospace")

        status1.set_text(f"LIVE   pts={len(xs)}   last STD={ys1[-1]}")
        status1.set_color("#00e5ff")

        status2.set_text(f"LIVE   pts={len(xs)}   last STD={ys2[-1]}")
        status2.set_color("#00e5ff")

        status3.set_text(f"LIVE   pts={len(xs)}   last STD={ys3[-1]}")
        status3.set_color("#00e5ff")

        status4.set_text(f"LIVE   pts={len(xs)}   last STD={ys4[-1]}")
        status4.set_color("#00e5ff")

        status5.set_text(f"LIVE   pts={len(xs)}   last STD={ys5[-1]}")
        status5.set_color("#00e5ff")

        status6.set_text(f"LIVE   pts={len(xs)}   last STD={ys6[-1]}")
        status6.set_color("#00e5ff")

        fig.canvas.draw_idle()

    ani = animation.FuncAnimation(fig, animate, interval=500, cache_frame_data=False)  # noqa: F841

    plt.tight_layout()
    plt.show()

# Main 
def main():
    my_path = get_output_path()

    f = open(my_path, "w", newline="")
    writer = csv.writer(f)
    atexit.register(cleanup, f)
    writer.writerow(["Time", "STD1: Capacitance", "DELTA1", "STD2: Conductance", "DELTA2", "MASS", "TEMP", "TEMP_IN", "FLOW", "Alert"])
    print(f"Logging to {my_path} ... Close the graph window or Ctrl+C to stop.\n")

    t = threading.Thread(target=serial_reader, args=(writer, f), daemon=True)
    t.start()

    # CONSIDDER USING THREADS TO GENERATE THE GRAPH AND THEREFORE, CAN USE TWO THREADS FOR TWO DIFFERENT GRAPHS
    # OTHERWISE REASSESS THE build_graph() FUNCTION SO THAT IT HAS MULTIPLE AXIS.
    build_graph2()


if __name__ == "__main__":
    main()
