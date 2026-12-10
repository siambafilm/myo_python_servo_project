import threading, queue, time, math
from collections import deque
import tkinter as tk
from tkinter import ttk, messagebox
import serial
import serial.tools.list_ports
from matplotlib.figure import Figure
from matplotlib.backends.backend_tkagg import FigureCanvasTkAgg

HISTORY = 600  # ~6 секунд при 100 Гц

PHASE_INFO = {
    "BLINK1": (1, "Приготовьтесь: полностью расслабьте мышцу.\nСветодиод мигает 3 раза."),
    "REST":   (2, "Держите мышцу РАССЛАБЛЕННОЙ.\nИдёт измерение состояния покоя."),
    "BLINK2": (3, "Приготовьтесь: сейчас сожмите мышцу\nс максимальным усилием."),
    "MAX":    (4, "СЖИМАЙТЕ на максимум и держите!\nИдёт измерение максимума."),
    "DONE":   (5, "Калибровка завершена."),
}
STEPS = [
    "1. Мигание: расслабьте мышцу",
    "2. Замер покоя (3 с)",
    "3. Мигание: приготовьтесь сжать",
    "4. Замер максимума (3 с)",
]


class App:
    def __init__(self, root):
        self.root = root
        root.title("EMG монитор")
        self.ser = None
        self.q = queue.Queue()
        self.running = False
        self.raw = deque([0] * HISTORY, maxlen=HISTORY)
        self.filt = deque([0] * HISTORY, maxlen=HISTORY)
        self.rest = None
        self.maxv = None
        self.phase_end = 0
        self.current_phase = None

        self.build_ui()
        self.refresh_ports()
        self.root.after(30, self.tick)
        self.root.after(100, self.update_countdown)
        root.protocol("WM_DELETE_WINDOW", self.on_close)

    def build_ui(self):
        top = ttk.LabelFrame(self.root, text="Подключение")
        top.pack(fill="x", padx=8, pady=4)
        self.port_var = tk.StringVar()
        self.baud_var = tk.StringVar(value="115200")
        ttk.Label(top, text="Порт:").pack(side="left", padx=4)
        self.port_box = ttk.Combobox(top, textvariable=self.port_var, width=14, state="readonly")
        self.port_box.pack(side="left")
        ttk.Button(top, text="Обновить", command=self.refresh_ports).pack(side="left", padx=4)
        ttk.Label(top, text="Скорость:").pack(side="left", padx=4)
        ttk.Combobox(top, textvariable=self.baud_var, width=8,
                     values=["9600", "57600", "115200", "230400"]).pack(side="left")
        self.conn_btn = ttk.Button(top, text="Подключить", command=self.toggle_connect)
        self.conn_btn.pack(side="left", padx=8)
        self.conn_lbl = ttk.Label(top, text="Не подключено", foreground="gray")
        self.conn_lbl.pack(side="left")

        st = ttk.LabelFrame(self.root, text="Состояние")
        st.pack(fill="x", padx=8, pady=4)
        self.status_lbl = tk.Label(st, text="РАССЛАБЛЕНА", font=("Arial", 20, "bold"),
                                   fg="white", bg="gray", width=16)
        self.status_lbl.pack(side="left", padx=8, pady=6)
        right = ttk.Frame(st)
        right.pack(side="left", fill="x", expand=True, padx=8)
        self.pct_lbl = ttk.Label(right, text="0 %", font=("Arial", 18))
        self.pct_lbl.pack(anchor="w")
        self.bar = ttk.Progressbar(right, maximum=100, length=300)
        self.bar.pack(fill="x")
        self.cfg_lbl = ttk.Label(right, text="Калибровка: нет данных")
        self.cfg_lbl.pack(anchor="w")

        mid = ttk.Frame(self.root)
        mid.pack(fill="both", expand=True, padx=8, pady=4)

        gf = ttk.LabelFrame(mid, text="График ЭМГ (выпрямленный сигнал и огибающая)")
        gf.pack(side="left", fill="both", expand=True)
        self.fig = Figure(figsize=(6, 3.2), dpi=100)
        self.ax = self.fig.add_subplot(111)
        self.ax.set_ylim(0, 300)
        self.ax.set_xlim(0, HISTORY)
        self.ax.grid(True, alpha=0.3)
        self.l_raw, = self.ax.plot([], [], color="#aaaaaa", lw=0.8, label="Выпрямленный")
        self.l_filt, = self.ax.plot([], [], color="#d62728", lw=1.6, label="Огибающая")
        self.l_rest = self.ax.axhline(0, color="green", ls="--", lw=1, visible=False, label="Покой")
        self.l_max = self.ax.axhline(0, color="blue", ls="--", lw=1, visible=False, label="Максимум")
        self.ax.legend(loc="upper left", fontsize=8)
        self.canvas = FigureCanvasTkAgg(self.fig, master=gf)
        self.canvas.get_tk_widget().pack(fill="both", expand=True)

        cf = ttk.LabelFrame(mid, text="Настройка")
        cf.pack(side="left", fill="y", padx=(8, 0))
        self.cal_btn = ttk.Button(cf, text="Настройка", command=self.start_cal, state="disabled")
        self.cal_btn.pack(padx=8, pady=8, fill="x")
        self.step_lbls = []
        for s in STEPS:
            l = tk.Label(cf, text=s, anchor="w", justify="left", fg="gray")
            l.pack(fill="x", padx=8)
            self.step_lbls.append(l)
        self.instr = tk.Label(cf, text="Нажмите «Настройка»,\nчтобы начать.",
                              wraplength=230, justify="left", font=("Arial", 11))
        self.instr.pack(padx=8, pady=10)
        self.count_lbl = tk.Label(cf, text="", font=("Arial", 40, "bold"))
        self.count_lbl.pack(pady=6)

    def refresh_ports(self):
        ports = [p.device for p in serial.tools.list_ports.comports()]
        self.port_box["values"] = ports
        if ports and not self.port_var.get():
            self.port_var.set(ports[0])

    def toggle_connect(self):
        if self.ser:
            self.disconnect()
            return
        try:
            self.ser = serial.Serial(self.port_var.get(), int(self.baud_var.get()), timeout=0.1)
        except Exception as e:
            messagebox.showerror("Ошибка", str(e))
            return
        self.running = True
        threading.Thread(target=self.reader, daemon=True).start()
        self.conn_btn.config(text="Отключить")
        self.conn_lbl.config(text="Подключено", foreground="green")
        self.cal_btn.config(state="normal")
        self.root.after(2000, lambda: self.send("GET"))  # Arduino перезагружается при открытии порта

    def disconnect(self):
        self.running = False
        time.sleep(0.15)
        if self.ser:
            try:
                self.ser.close()
            except Exception:
                pass
        self.ser = None
        self.conn_btn.config(text="Подключить")
        self.conn_lbl.config(text="Не подключено", foreground="gray")
        self.cal_btn.config(state="disabled")

    def send(self, text):
        if self.ser:
            try:
                self.ser.write((text + "\n").encode())
            except Exception as e:
                self.conn_lbl.config(text=f"Ошибка: {e}", foreground="red")

    def reader(self):
        while self.running and self.ser:
            try:
                line = self.ser.readline().decode(errors="ignore").strip()
            except Exception:
                break
            if line:
                self.q.put(line)

    def start_cal(self):
        for l in self.step_lbls:
            l.config(fg="gray", font=("Arial", 9))
        self.count_lbl.config(text="")
        self.instr.config(text="Отправка команды…")
        self.send("CAL")

    def tick(self):
        last_d = None
        try:
            while True:
                line = self.q.get_nowait()
                p = line.split(",")
                if p[0] == "D" and len(p) >= 6:
                    try:
                        self.raw.append(int(p[2]) / 10.0)
                        self.filt.append(int(p[3]) / 10.0)
                        last_d = (float(p[4]), p[5] == "1")
                    except ValueError:
                        pass
                elif p[0] == "PH" and len(p) >= 3:
                    self.on_phase(p[1], int(p[2]))
                elif p[0] == "CAL" and len(p) >= 3:
                    self.rest, self.maxv = int(p[1]) / 10.0, int(p[2]) / 10.0
                    self.cfg_lbl.config(text=f"Покой: {self.rest:.1f}   Максимум: {self.maxv:.1f}")
                    self.l_rest.set_ydata([self.rest] * 2)
                    self.l_rest.set_visible(True)
                    self.l_max.set_ydata([self.maxv] * 2)
                    self.l_max.set_visible(True)
                elif p[0] == "ERR":
                    self.current_phase = None
                    self.count_lbl.config(text="")
                    messagebox.showwarning("Калибровка", ",".join(p[1:]))
        except queue.Empty:
            pass

        if last_d:
            pct, pressed = last_d
            self.pct_lbl.config(text=f"{pct:.0f} %")
            self.bar["value"] = pct
            self.status_lbl.config(text="СЖАТА" if pressed else "РАССЛАБЛЕНА",
                                   bg="#d62728" if pressed else "gray")
        self.redraw()
        self.root.after(40, self.tick)

    def redraw(self):
        x = range(HISTORY)
        raw = list(self.raw)
        filt = list(self.filt)
        self.l_raw.set_data(x, raw)
        self.l_filt.set_data(x, filt)
        top = max(10.0, max(raw), max(filt), self.maxv or 0) * 1.15
        self.ax.set_ylim(0, top)
        self.canvas.draw_idle()

    def on_phase(self, name, dur_ms):
        self.current_phase = name
        self.phase_end = time.time() + dur_ms / 1000.0
        step, text = PHASE_INFO.get(name, (0, name))
        self.instr.config(text=text)
        for i, l in enumerate(self.step_lbls, 1):
            if i == step:
                l.config(fg="black", font=("Arial", 9, "bold"))
            elif i < step:
                l.config(fg="green", font=("Arial", 9))
            else:
                l.config(fg="gray", font=("Arial", 9))
        if name == "DONE":
            for l in self.step_lbls:
                l.config(fg="green")
            self.count_lbl.config(text="✓")
            self.current_phase = None

    def update_countdown(self):
        if self.current_phase:
            left = max(0, self.phase_end - time.time())
            self.count_lbl.config(text=str(math.ceil(left)) if left > 0 else "0")
        self.root.after(100, self.update_countdown)

    def on_close(self):
        self.disconnect()
        self.root.destroy()


if __name__ == "__main__":
    root = tk.Tk()
    App(root)
    root.mainloop()