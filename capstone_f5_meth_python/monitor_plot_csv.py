import serial
import atexit
import sys
import csv
from pathlib import Path
import time
import matplotlib.pyplot as plt
import matplotlib.animation as animation
from collections import deque


# func to cleanup and close open file
def cleanup(f):
    print("Performing final cleanup of CSV Data...")
    f.close()
    print(f"Is file closed? {f.closed}")

# --- CONFIGURATION ---
SERIAL_PORT = 'COM13'
BAUD_RATE = 38400 
MAX_POINTS = 1000   
KEEP_ALL_HISTORY = False  # Set to True if you want the graph to start at 0 and squish (getting slower over time)

# print an indicator that the system is ready for hte reset button to be pressed
print("Ready to BEGIN!")

# change the COM# to match what is being used by the laptop (can be checked in the data visualizer)
with serial.Serial(SERIAL_PORT, BAUD_RATE, timeout=1.15) as ser:
    ser.reset_input_buffer()
    while True:
        if ser.readline() == b'\r':
            break
        else:
            continue

    if ser.isOpen():
        print(f"Serial port {ser.port} is open: {ser.isOpen()}")
    
    cmd_code = [
        '0',
        '1',
        '1',
        '1',
        '2',
        '500',
        '550'
        ]

    for index, cmd in enumerate(cmd_code):
        if isinstance(cmd, str):
            cmd = cmd.encode('ascii')
        if not cmd.endswith(b'\r\n'):
            cmd += b'\r\n'

        ser.write(cmd)
        ser.flush()
        while True:
            data = ser.readline()
            print(data)
            if data == b'' or index==len(cmd_code)-1:
                break
   
    # --- FILE SETUP ---
    og_path = 'data/monitor_data_'
    my_path = ''
    max_files = 25
    for i in range(max_files):
        print(f"checking:  {og_path}{i}")

        if not Path(f"{og_path}{i}.csv").exists():
            my_path = my_path + f"{og_path}{i}.csv"
            break

        if i == max_files-1:
            print(f"There are ~{max_files} Files of data already collected (delete some)")
            sys.exit(1)

    f = open(my_path, 'w', newline='')
    writer = csv.writer(f)
    
    atexit.register(cleanup, f)

    writer.writerow(["Time", "Value"])

    # --- SETUP DATA ---
    # If KEEP_ALL_HISTORY is True, we remove the limit (maxlen=None)
    # Warning: This will get slow after a few thousand points!
    buffer_limit = None if KEEP_ALL_HISTORY else MAX_POINTS
    x_data = deque(maxlen=buffer_limit)
    y_data = deque(maxlen=buffer_limit)

    # Reset start time RIGHT NOW so the graph always starts at t=0
    start_time = time.time()

    # --- SETUP PLOT ---
    fig, ax = plt.subplots()
    line, = ax.plot([], [], 'b-') 

    ax.set_title("Real-Time Sensor Data")
    ax.set_xlabel("Time (s)")
    ax.set_ylabel("Sensor Value")
    ax.grid(True)

    def update(frame):
        while ser.in_waiting:
            try:
                line_str = ser.readline().decode('ascii').strip()
                if line_str:
                    value = float(line_str)
                    # Calculate time relative to THIS run
                    current_time = time.time() - start_time
                    
                    # updates the current csv file
                    new_row_data = [current_time, value]
                    writer.writerow(new_row_data)

                    x_data.append(current_time)
                    y_data.append(value)
            except:
                pass

        # Update line
        line.set_data(x_data, y_data)
        
        # Dynamic Scaling
        if x_data:
            # X-Axis: Follow the data
            ax.set_xlim(min(x_data), max(x_data) + 0.1)
            
            # Y-Axis: Auto-scale with a little padding
            ymin, ymax = min(y_data), max(y_data)
            margin = (ymax - ymin) * 0.1 if ymax != ymin else 10
            ax.set_ylim(ymin - margin, ymax + margin)

        return line,

    # Run
    ani = animation.FuncAnimation(fig, update, interval=25, blit=False, cache_frame_data=False)
    plt.show()