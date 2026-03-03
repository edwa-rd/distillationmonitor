#this is the code for logging the values to a csv file.
#Flash main.cpp to the pi pico then run this in the terminal. Use python live_csv_logging.py
import serial
import csv
from datetime import datetime

PORT = "/dev/tty.usbmodem1101"        # Change to your Pico's port (e.g. /dev/ttyACM0 on Linux/Mac)
BAUD = 38400
OUTPUT_FILE = "methanol_log.csv"

with serial.Serial(PORT, BAUD, timeout=1) as ser, \
     open(OUTPUT_FILE, "w", newline="") as csvfile:
    
    writer = csv.writer(csvfile)
    writer.writerow(["Time", "STD", "DELTA", "Alert"])  # Header

    print(f"Logging to {OUTPUT_FILE} ... Press Ctrl+C to stop.")
    alert_line = ""

    while True:
        line = ser.readline().decode("utf-8", errors="ignore").strip()
        if not line:
            continue

        print(line)  # Still show output in terminal

        # Capture alert lines
        if "DETECTED" in line or "PRESENT" in line:
            alert_line = line.replace("!!!","").replace(">>>","").replace("<<<","").strip()
            continue

        # Parse data lines like: 10s  STD=601  DELTA=1
        if "STD=" in line and "DELTA=" in line:
            try:
                time_val = line.split("s")[0].strip()
                std_val  = line.split("STD=")[1].split("\t")[0].strip()
                delta_val = line.split("DELTA=")[1].strip()
                writer.writerow([time_val, std_val, delta_val, alert_line])
                csvfile.flush()  # Write immediately, don't buffer
                alert_line = ""  # Reset after writing
            except Exception as e:
                print(f"Parse error: {e}")
