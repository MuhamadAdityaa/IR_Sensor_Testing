
import tkinter as tk
import serial
from PIL import Image, ImageTk

# Sesuaikan dengan port ESP32 milikmu
PORT = "COM3"
BAUD_RATE = 115200

# Hubungkan ke ESP32
ser = serial.Serial(PORT, BAUD_RATE, timeout=0)

root = tk.Tk()
root.title("ESP32 IR Detector")
root.geometry("600x500")
root.configure(bg="#151923")

title = tk.Label(
    root,
    text="IR SENSOR MONITOR",
    font=("Arial", 20, "bold"),
    fg="white",
    bg="#151923"
)
title.pack(pady=20)

# Muat foto dari folder yang sama dengan gui.py
foto = Image.open("image.png")
foto.thumbnail((350, 280))
foto_tk = ImageTk.PhotoImage(foto)

# Tempat menampilkan foto
image_label = tk.Label(
    root,
    bg="#151923"
)

message = tk.Label(
    root,
    text="Menunggu objek...",
    font=("Arial", 18, "bold"),
    fg="#aaaaaa",
    bg="#151923"
)
message.pack(pady=15)

status = tk.Label(
    root,
    text="Sensor siap",
    font=("Arial", 11),
    fg="white",
    bg="#151923"
)
status.pack(pady=5)


def check_sensor():
    try:
        while ser.in_waiting:
            data = ser.readline().decode(
                "utf-8", errors="ignore"
            ).strip()

            if data == "DETECTED":
                image_label.config(image=foto_tk)
                image_label.pack(
                    before=message,
                    pady=5
                )

                message.config(
                    text="Objek terdeteksi!",
                    fg="#4ade80"
                )
                status.config(
                    text="Foto ditampilkan"
                )

            elif data == "CLEAR":
                image_label.pack_forget()

                message.config(
                    text="Menunggu objek...",
                    fg="#aaaaaa"
                )
                status.config(
                    text="Tidak ada objek"
                )

    except serial.SerialException:
        status.config(text="Koneksi terputus")

    root.after(50, check_sensor)


def close_app():
    if ser.is_open:
        ser.close()
    root.destroy()


root.protocol("WM_DELETE_WINDOW", close_app)
root.after(50, check_sensor)
root.mainloop()
