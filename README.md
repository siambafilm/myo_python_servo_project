**Язык / Language / Sprache:** [Русский](#русский) | [English](#english) | [Deutsch](#deutsch)

---

<a name="русский"></a>
# Миоэлектрическое управление сервоприводом (sEMG → Arduino → ПК)

Учебный прототип системы управления протезом: датчик поверхностной ЭМГ считывает активность мышцы предплечья, Arduino превращает её в процент сжатия и плавно поворачивает сервопривод, а программа на ПК показывает состояние, график сигнала и проводит калибровку.

![Демонстрация работы системы](docs/demo.gif)

> Это учебный исследовательский прототип, а не медицинское изделие. Его нельзя использовать в качестве протеза и испытывать на людях с ампутацией без этического и технического контроля.

## Возможности

- Определение состояния «мышца сжата / расслаблена» с гистерезисом (включение при 50 %, выключение при 35 %).
- Отображение процента сжатия в реальном времени.
- Плавное пропорциональное управление сервоприводом: чем сильнее сжатие, тем больше угол.
- График сигнала ЭМГ (выпрямленный сигнал и огибающая) с линиями покоя и максимума.
- Калибровка одной кнопкой с пошаговыми подсказками и обратным отсчётом на экране, дублирующими мигание светодиода на Arduino.
- Сохранение результатов калибровки в EEPROM: после перезапуска повторять её не нужно.
- Выбор порта и скорости подключения в интерфейсе.

## Оборудование

| Компонент | Описание |
|---|---|
| Микроконтроллер | Arduino Nano (ATmega328P, клон на CH340, USB Type-C) |
| Датчик ЭМГ | Sichiray DLH-20200427-A rev1.0, аналоговый выход |
| Сервопривод | Любая серво с управлением по ШИМ (тестировалось на малых сервоприводах типа SG90/MG90S) |
| Питание серво | Отдельный источник 5 В с общей землёй |
| Дополнительно | Электролитический конденсатор 470–1000 мкФ рядом с серво (рекомендуется) |

## Подключение

| Элемент | Куда подключается |
|---|---|
| Выход сигнала датчика | `A0` |
| Питание и GND датчика | По документации производителя на модуль |
| Сигнал серво (жёлтый/оранжевый) | `D9` |
| Питание серво (красный) | + внешнего источника 5 В |
| Земля серво (чёрный/коричневый) | GND внешнего источника и GND Arduino |
| Светодиод калибровки | Встроенный `D13` |

Важно: GND внешнего источника питания серво обязательно соедините с GND Arduino. Без общей земли сигнал на `D9` не распознаётся. Если питание серво недостаточное или нестабильное, серво не двигается или Arduino перезагружается.

## Размещение датчика

Датчик крепится на внутреннюю (ладонную) сторону предплечья, на мышцу-сгибатель пальцев, ближе к самому толстому месту мышечного брюшка, примерно на ширину трёх пальцев ниже локтя. Контакты ориентируются вдоль мышцы. Кожа должна быть чистой и сухой, прижим плотным, но без пережатия кровотока. Если сигнал шумит, протрите кожу спиртом, дайте высохнуть и при необходимости уберите волосы.

## Установка

### Требования

- Arduino IDE 1.8.x или 2.x с установленными пакетом **Arduino AVR Boards** и библиотекой **Servo**
- Python 3.9+
- Linux: пакет `python3-tk`

### Зависимости Python

```bash
pip install pyserial matplotlib
```

### Linux: права и драйверы

Для клона Nano на чипе CH340 драйвер уже есть в ядре Linux. Нужно только разрешить доступ к порту и убрать службу, которая его перехватывает:

```bash
sudo usermod -aG dialout $USER
sudo apt remove brltty
sudo apt install python3-tk
```

После этого выйдите из системы и войдите снова. Плата появится как `/dev/ttyUSB0`.

## Запуск

1. Откройте `arduino_firmware/arduino_firmware.ino` в Arduino IDE.
2. Выберите плату **Arduino Nano**, процессор **ATmega328P** (при ошибках загрузки попробуйте **ATmega328P (Old Bootloader)**) и порт `/dev/ttyUSB0`.
3. Загрузите прошивку и закройте монитор порта Arduino IDE, иначе порт будет занят.
4. Запустите программу на ПК:

```bash
python3 python/emg_monitor.py
```

5. Выберите порт и скорость `115200`, нажмите **Подключить**. Подождите пару секунд: Arduino перезагружается при открытии порта.

## Калибровка

Нажмите кнопку **Настройка** и следуйте подсказкам на экране. Они дублируют мигание светодиода на плате:

| Шаг | Что происходит | Что делать |
|---|---|---|
| 1 | Светодиод мигает 3 раза | Приготовьтесь, полностью расслабьте мышцу |
| 2 | Замер покоя, 3 секунды | Держите мышцу расслабленной |
| 3 | Светодиод мигает 3 раза | Приготовьтесь сжать мышцу с максимальным усилием |
| 4 | Замер максимума, 3 секунды | Сожмите мышцу на максимум и держите |

На экране во время каждого шага отображается обратный отсчёт. После завершения на графике появляются линии покоя и максимума, а значения сохраняются в EEPROM. Если разница между покоем и максимумом слишком мала, калибровка отклоняется с сообщением об ошибке. Тогда проверьте контакт электродов и положение датчика.

Во время калибровки в покое не напрягайте руку и не двигайте датчик.

## Как это работает

### Обработка сигнала на Arduino

Датчик отдаёт сырой сигнал ЭМГ, который колеблется вокруг среднего уровня. При сжатии мышцы растёт размах колебаний, а среднее почти не меняется. Поэтому простое усреднение сырых значений не работает. Прошивка делает следующее:

1. Опрашивает `A0` с частотой 1 кГц.
2. Вычисляет средний уровень `baseline` медленным экспоненциальным фильтром.
3. Выпрямляет сигнал: берёт модуль отклонения от `baseline`.
4. Сглаживает его экспоненциальным фильтром (огибающая, около 50 мс).
5. Нормирует огибающую в проценты по результатам калибровки: `0 %` соответствует покою, `100 %` максимуму. Значения ниже мёртвой зоны (5 %) считаются нулём.
6. Определяет состояние «сжата» с гистерезисом (включение при 50 %, выключение при 35 %).
7. Плавно двигает серво к целевому углу: цель зависит от процента сжатия, а сглаживание цели даёт плавное движение.

Значения передаются в десятых долях отсчёта АЦП, чтобы малый сигнал не терялся. Программа на ПК делит их на 10 при показе.

### Протокол обмена

Данные идут по Serial (115200 бод) строками в текстовом формате:

| Сообщение | Направление | Формат | Назначение |
|---|---|---|---|
| Данные | Arduino → ПК | `D,время_мс,сырой,огибающая,процент,состояние` | Поток измерений (~100 Гц) |
| Фаза калибровки | Arduino → ПК | `PH,имя,длительность_мс` | Начало шага калибровки |
| Калибровка | Arduino → ПК | `CAL,покой,максимум` | Текущие значения калибровки |
| Ошибка | Arduino → ПК | `ERR,текст` | Сообщение об ошибке |
| Запуск калибровки | ПК → Arduino | `CAL` | Начать калибровку |
| Запрос настроек | ПК → Arduino | `GET` | Запросить значения калибровки |

## Настройка параметров

Параметры в начале прошивки:

| Константа | Назначение |
|---|---|
| `ANGLE_MIN`, `ANGLE_MAX` | Крайние углы серво |
| `SERVO_SMOOTH` | Плавность движения (меньше = плавнее, диапазон 0,02–0,2) |
| `PRESS_ON`, `PRESS_OFF` | Пороги включения и выключения статуса «сжата», % |
| `DEADBAND` | Мёртвая зона у нуля, % |
| `ENV_ALPHA` | Сглаживание огибающей (меньше = плавнее, но с большей задержкой) |
| `MIN_SPAN` | Минимальная разница максимум − покой для принятия калибровки |

## Решение проблем

| Проблема | Что проверить |
|---|---|
| `Permission denied` при подключении | Добавить пользователя в группу `dialout`, перезайти в систему |
| Порт не появляется | Удалить `brltty`, переподключить плату, проверить `ls /dev/ttyUSB*` |
| Ошибка `Servo.h: нет такого файла` | Установить библиотеку Servo в менеджере библиотек Arduino IDE или переустановить пакет Arduino AVR Boards |
| Серво не двигается или дёргается | Проверить внешнее питание, общую землю с Arduino и пин `D9`; добавить конденсатор 470–1000 мкФ |
| Нет данных на графике | Закрыть монитор порта Arduino IDE, проверить скорость 115200 |
| Калибровка отклоняется | Улучшить контакт электродов, сместить датчик на 1–2 см по мышце, сжать сильнее |
| Процент не растёт при сжатии | Пройти калибровку заново, проверить положение датчика |

## Структура проекта

```text
├── arduino_firmware/
│   └── arduino_firmware.ino # прошивка Arduino
├── python/
│   └── emg_monitor.py       # программа для ПК
├── docs/
│   └── demo.gif             # демонстрация работы
└── README.md
```

## Ограничения

- Используется один канал ЭМГ и одна мышца.
- Управление построено на простой нормировке по калибровке без фильтрации сетевой наводки 50 Гц и без распознавания жестов.
- Калибровка зависит от положения электродов и состояния кожи, поэтому после перестановки датчика её нужно повторить.

## Планы развития

- Второй канал (сгибатель и разгибатель) и управление скоростью кисти.
- Переключение хватов через ко-сокращение.
- Фильтрация сетевой наводки и обнаружение отвала электрода.
- Запись данных и офлайн-анализ: ложные срабатывания, задержка отклика.

## Лицензия

MIT

[↑ Наверх / К выбору языка](#русский)

---

<a name="english"></a>
# Myoelectric Servo Control (sEMG → Arduino → PC)

An educational prototype of a prosthetic control system: a surface EMG sensor reads forearm muscle activity, an Arduino converts it into a contraction percentage and smoothly rotates a servo motor, while a PC application displays the status, plots the signal, and manages calibration.

![System Demonstration](docs/demo.gif)

> This is an educational research prototype, not a medical device. It must not be used as a prosthesis or tested on individuals with amputations without proper ethical and technical oversight.

## Features

- Detection of "muscle contracted / relaxed" states with hysteresis (triggers ON at 50%, OFF at 35%).
- Real-time display of contraction percentage.
- Smooth proportional servo control: the stronger the contraction, the larger the angle.
- Real-time EMG signal plot (rectified signal and envelope) showing rest and maximum threshold lines.
- One-button calibration with step-by-step on-screen prompts and countdowns mirroring the Arduino's onboard LED blinks.
- Persistent calibration storage in EEPROM: no need to recalibrate after rebooting.
- In-app selection of serial port and baud rate.

## Hardware

| Component | Description |
|---|---|
| Microcontroller | Arduino Nano (ATmega328P, CH340 clone, USB Type-C) |
| EMG Sensor | Sichiray DLH-20200427-A rev1.0, analog output |
| Servo Motor | Any PWM-controlled servo (tested on micro servos like SG90/MG90S) |
| Servo Power | External 5 V power supply sharing a common ground |
| Optional | 470–1000 µF electrolytic capacitor near the servo (recommended) |

## Wiring

| Element | Connection |
|---|---|
| Sensor signal output | `A0` |
| Sensor VCC & GND | According to the manufacturer's module documentation |
| Servo signal (yellow/orange) | `D9` |
| Servo power (red) | + of external 5 V supply |
| Servo ground (black/brown) | External supply GND and Arduino GND |
| Calibration LED | Built-in `D13` |

Important: Make sure to connect the GND of the external servo power supply to the Arduino GND. Without a common ground, the PWM signal on `D9` will not be recognized. If the servo power supply is insufficient or unstable, the servo will fail to move or the Arduino will reset.

## Sensor Placement

Attach the sensor to the inner (palmar) side of the forearm over the flexor digitorum muscle, near the thickest part of the muscle belly, roughly three finger-widths below the elbow. Align the contacts along the length of the muscle. The skin must be clean and dry; ensure firm contact without restricting blood flow. If the signal is noisy, wipe the skin with alcohol, let it dry, and shave excess hair if necessary.

## Installation

### Requirements

- Arduino IDE 1.8.x or 2.x with the **Arduino AVR Boards** package and **Servo** library installed
- Python 3.9+
- Linux: `python3-tk` package

### Python Dependencies

```bash
pip install pyserial matplotlib
```

### Linux: Permissions and Drivers

For an Arduino Nano clone with a CH340 chip, the driver is already built into the Linux kernel. You only need to grant serial port access and remove the service that intercepts it:

```bash
sudo usermod -aG dialout $USER
sudo apt remove brltty
sudo apt install python3-tk
```

Log out and log back in for the changes to take effect. The board will appear as `/dev/ttyUSB0`.

## Running the Project

1. Open `arduino_firmware/arduino_firmware.ino` in the Arduino IDE.
2. Select the **Arduino Nano** board, **ATmega328P** processor (if upload fails, try **ATmega328P (Old Bootloader)**), and port `/dev/ttyUSB0`.
3. Upload the firmware and close the Arduino IDE Serial Monitor so the port isn't occupied.
4. Launch the PC application:

```bash
python3 python/emg_monitor.py
```

5. Select the port and baud rate `115200`, then click **Connect** (Настройка / Подключить). Wait a couple of seconds as the Arduino resets when the serial port opens.

## Calibration

Click the **Calibrate / Setup** (Настройка) button and follow the on-screen instructions, which mirror the onboard LED blinks:

| Step | What happens | What to do |
|---|---|---|
| 1 | LED blinks 3 times | Get ready, completely relax your muscle |
| 2 | Rest measurement, 3 seconds | Keep the muscle relaxed |
| 3 | LED blinks 3 times | Get ready to contract your muscle with maximum effort |
| 4 | Max measurement, 3 seconds | Contract the muscle as hard as possible and hold |

A countdown is displayed on screen during each step. Once finished, the rest and maximum lines appear on the plot, and the values are saved to EEPROM. If the difference between rest and maximum is too small, calibration is rejected with an error message—check electrode contact and sensor placement if this occurs.

Do not tense your arm or move the sensor during the rest calibration phase.

## How It Works

### Signal Processing on Arduino

The sensor outputs a raw EMG signal that oscillates around a baseline level. When the muscle contracts, the amplitude of these oscillations increases while the average stays nearly constant—meaning simple averaging of raw values won't work. Instead, the firmware performs the following steps:

1. Samples `A0` at 1 kHz.
2. Calculates the `baseline` using a slow exponential filter.
3. Rectifies the signal by taking the absolute deviation from the `baseline`.
4. Smooths it using an exponential filter (envelope, ~50 ms).
5. Normalizes the envelope into a percentage based on calibration values: `0%` corresponds to rest, and `100%` to maximum. Values below the deadband (5%) are treated as zero.
6. Determines the "contracted" state using hysteresis (ON at 50%, OFF at 35%).
7. Smoothly moves the servo toward the target angle: the target depends on the contraction percentage, and target smoothing ensures fluid motion.

Values are transmitted in tenths of an ADC count to preserve small signal details. The PC application divides them by 10 for display.

### Communication Protocol

Data is transmitted over Serial (115200 baud) as newline-terminated text strings:

| Message | Direction | Format | Purpose |
|---|---|---|---|
| Data | Arduino → PC | `D,time_ms,raw,envelope,percent,state` | Measurement stream (~100 Hz) |
| Calibration phase | Arduino → PC | `PH,name,duration_ms` | Start of a calibration step |
| Calibration | Arduino → PC | `CAL,rest,max` | Current calibration values |
| Error | Arduino → PC | `ERR,text` | Error message |
| Start calibration | PC → Arduino | `CAL` | Initiate calibration |
| Request settings | PC → Arduino | `GET` | Request stored calibration values |

## Parameter Tuning

Parameters located at the top of the firmware:

| Constant | Purpose |
|---|---|
| `ANGLE_MIN`, `ANGLE_MAX` | Servo endpoint angles |
| `SERVO_SMOOTH` | Motion smoothness (lower = smoother, range 0.02–0.2) |
| `PRESS_ON`, `PRESS_OFF` | Trigger ON and OFF thresholds for the "contracted" state, % |
| `DEADBAND` | Zero deadband, % |
| `ENV_ALPHA` | Envelope smoothing (lower = smoother, but introduces higher latency) |
| `MIN_SPAN` | Minimum `max − rest` difference required to accept calibration |

## Troubleshooting

| Issue | What to check |
|---|---|
| `Permission denied` on connect | Add your user to the `dialout` group and re-login |
| Port does not appear | Remove `brltty`, reconnect the board, check `ls /dev/ttyUSB*` |
| `Servo.h: No such file or directory` | Install the Servo library via Arduino IDE Library Manager or reinstall Arduino AVR Boards |
| Servo doesn't move or jitters | Check external power, common ground with Arduino, and pin `D9`; add a 470–1000 µF capacitor |
| No data on the plot | Close the Arduino IDE Serial Monitor, verify baud rate is 115200 |
| Calibration is rejected | Improve electrode contact, shift the sensor 1–2 cm along the muscle, squeeze harder |
| Percentage doesn't rise when squeezing | Re-run calibration, verify sensor placement |

## Project Structure

```text
├── arduino_firmware/
│   └── arduino_firmware.ino # Arduino firmware
├── python/
│   └── emg_monitor.py       # PC application
├── docs/
│   └── demo.gif             # System demonstration
└── README.md
```

## Limitations

- Uses a single EMG channel and a single muscle group.
- Control relies on basic calibration normalization without 50 Hz mains hum filtering or gesture recognition.
- Calibration depends on electrode placement and skin condition, requiring recalibration whenever the sensor is repositioned.

## Roadmap

- Dual-channel support (flexor and extensor) for hand velocity control.
- Grip switching via co-contraction.
- Mains hum filtering and electrode lead-off detection.
- Data logging and offline analysis (false triggers, response latency).

## License

MIT

[↑ Back to Top / Language Selection](#русский)

---

<a name="deutsch"></a>
# Myoelektrische Servosteuerung (sEMG → Arduino → PC)

Ein Lehrprototyp eines Prothesensteuerungssystems: Ein Oberflächen-EMG-Sensor erfasst die Muskelaktivität des Unterarms, ein Arduino wandelt diese in einen Kontraktionsprozentsatz um und dreht einen Servomotor stufenlos, während ein PC-Programm den Status und den Signalverlauf anzeigt sowie die Kalibrierung durchführt.

![Systemdemonstration](docs/demo.gif)

> Dies ist ein akademischer Forschungsprototyp und kein Medizinprodukt. Er darf ohne entsprechende ethische und technische Aufsicht nicht als Prothese verwendet oder an Menschen mit Amputationen getestet werden.

## Funktionen

- Erkennung des Zustands „Muskel angespannt / entspannt“ mit Hysterese (Aktivierung bei 50 %, Deaktivierung bei 35 %).
- Echtzeitanzeige des Kontraktionsprozentsatzes.
- Sanfte, proportionale Servosteuerung: Je stärker die Kontraktion, desto größer der Winkel.
- Echtzeit-EMG-Signaldiagramm (gleichgerichtetes Signal und Hüllkurve) mit Linien für Ruhe- und Maximalwerte.
- Ein-Klick-Kalibrierung mit schrittweisen Bildschirmanweisungen und Countdown, synchronisiert mit dem Blinken der Arduino-LED.
- Speicherung der Kalibrierungsdaten im EEPROM: Nach einem Neustart ist keine erneute Kalibrierung erforderlich.
- Auswahl von seriellem Port und Baudrate direkt in der Benutzeroberfläche.

## Hardware

| Komponente | Beschreibung |
|---|---|
| Mikrocontroller | Arduino Nano (ATmega328P, CH340-Klon, USB Type-C) |
| EMG-Sensor | Sichiray DLH-20200427-A rev1.0, analoger Ausgang |
| Servomotor | Beliebiger PWM-gesteuerter Servo (getestet mit Mikroservos wie SG90/MG90S) |
| Servo-Stromversorgung | Externe 5-V-Spannungsquelle mit gemeinsamer Masse (GND) |
| Optional | Elektrolytkondensator 470–1000 µF nahe am Servo (empfohlen) |

## Verkabelung

| Element | Anschluss |
|---|---|
| Sensorsignalausgang | `A0` |
| Sensor VCC & GND | Gemäß Herstellerdokumentation des Moduls |
| Servosignal (gelb/orange) | `D9` |
| Servostromversorgung (rot) | + der externen 5-V-Quelle |
| Servomasse (schwarz/braun) | GND der externen Quelle und Arduino GND |
| Kalibrierungs-LED | Integrierte `D13` |

Wichtig: Verbinden Sie unbedingt den GND der externen Servo-Stromversorgung mit dem GND des Arduino. Ohne gemeinsame Masse wird das PWM-Signal an `D9` nicht erkannt. Bei unzureichender oder instabiler Stromversorgung bewegt sich der Servo nicht oder der Arduino startet neu.

## Sensorplatzierung

Befestigen Sie den Sensor an der Innenseite (Handflächenseite) des Unterarms über dem Fingerbeugemuskel (Musculus flexor digitorum), nahe der dicksten Stelle des Muskelbauchs, etwa drei Fingerbreit unterhalb des Ellenbogens. Richten Sie die Kontakte längs zum Muskel aus. Die Haut muss sauber und trocken sein; sorgen Sie für festen Kontakt, ohne die Blutzufuhr abzuschnüren. Bei verrauschtem Signal die Haut mit Alkohol reinigen, trocknen lassen und gegebenenfalls Haare entfernen.

## Installation

### Voraussetzungen

- Arduino IDE 1.8.x oder 2.x mit installiertem Paket **Arduino AVR Boards** und der Bibliothek **Servo**
- Python 3.9+
- Linux: Paket `python3-tk`

### Python-Abhängigkeiten

```bash
pip install pyserial matplotlib
```

### Linux: Berechtigungen und Treiber

Für einen Arduino Nano-Klon mit CH340-Chip ist der Treiber bereits im Linux-Kernel enthalten. Sie müssen lediglich den Zugriff auf den Port erlauben und einen störenden Dienst entfernen:

```bash
sudo usermod -aG dialout $USER
sudo apt remove brltty
sudo apt install python3-tk
```

Melden Sie sich anschließend ab und wieder an. Das Board erscheint als `/dev/ttyUSB0`.

## Starten

1. Öffnen Sie `arduino_firmware/arduino_firmware.ino` in der Arduino IDE.
2. Wählen Sie das Board **Arduino Nano**, den Prozessor **ATmega328P** (falls das Hochladen fehlschlägt, versuchen Sie **ATmega328P (Old Bootloader)**) und den Port `/dev/ttyUSB0`.
3. Laden Sie die Firmware hoch und schließen Sie den Seriellen Monitor der Arduino IDE, damit der Port nicht blockiert ist.
4. Starten Sie das PC-Programm:

```bash
python3 python/emg_monitor.py
```

5. Wählen Sie den Port und die Baudrate `115200` und klicken Sie auf **Verbinden** (Настройка / Подключить). Warten Sie einige Sekunden, da der Arduino beim Öffnen des Ports neu startet.

## Kalibrierung

Klicken Sie auf die Schaltfläche **Kalibrieren / Setup** (Настройка) und folgen Sie den Anweisungen auf dem Bildschirm, die dem Blinken der LED auf dem Board entsprechen:

| Schritt | Was passiert | Was zu tun ist |
|---|---|---|
| 1 | LED blinkt 3-mal | Bereitmachen, Muskel vollständig entspannen |
| 2 | Ruhemessung, 3 Sekunden | Muskel entspannt halten |
| 3 | LED blinkt 3-mal | Bereitmachen, Muskel mit maximaler Kraft anzuspannen |
| 4 | Maximalmessung, 3 Sekunden | Muskel maximal anspannen und halten |

Während jedes Schritts wird auf dem Bildschirm ein Countdown angezeigt. Nach Abschluss erscheinen die Ruhe- und Maximallinien im Diagramm und die Werte werden im EEPROM gespeichert. Ist der Unterschied zwischen Ruhe- und Maximalwert zu gering, wird die Kalibrierung mit einer Fehlermeldung abgebrochen – prüfen Sie in diesem Fall den Elektrodenkontakt und die Sensorposition.

Spannen Sie während der Ruhekalibrierung den Arm nicht an und bewegen Sie den Sensor nicht.

## Funktionsweise

### Signalverarbeitung auf dem Arduino

Der Sensor liefert ein rohes EMG-Signal, das um einen Mittelwert schwankt. Bei Muskelkontraktion nimmt die Amplitude dieser Schwankungen zu, während der Mittelwert nahezu unverändert bleibt – eine einfache Mittelwertbildung der Rohwerte funktioniert daher nicht. Stattdessen führt die Firmware folgende Schritte aus:

1. Abtastung von `A0` mit 1 kHz.
2. Berechnung der Grundlinie (`baseline`) über einen langsamen exponentiellen Filter.
3. Gleichrichtung des Signals durch Bildung der absoluten Abweichung von `baseline`.
4. Glättung mittels exponentiellem Filter (Hüllkurve, ca. 50 ms).
5. Normierung der Hüllkurve in Prozent anhand der Kalibrierungswerte: `0 %` entspricht Ruhe, `100 %` dem Maximum. Werte unterhalb der Totzone (5 %) werden als null behandelt.
6. Bestimmung des Zustands „angespannt“ mit Hysterese (Ein bei 50 %, Aus bei 35 %).
7. Sanfte Bewegung des Servos zum Zielwinkel: Das Ziel hängt vom Kontraktionsprozentsatz ab, und eine Zielglättung sorgt für flüssige Bewegungen.

Die Werte werden in Zehnteln eines ADC-Schritts übertragen, damit schwache Signale nicht verloren gehen. Das PC-Programm teilt sie zur Anzeige durch 10.

### Kommunikationsprotokoll

Die Daten werden über Serial (115200 Baud) als zeilenweise Textstrings übertragen:

| Nachricht | Richtung | Format | Zweck |
|---|---|---|---|
| Daten | Arduino → PC | `D,Zeit_ms,Rohwert,Hüllkurve,Prozent,Status` | Messdatenstrom (~100 Hz) |
| Kalibrierungsphase | Arduino → PC | `PH,Name,Dauer_ms` | Beginn eines Kalibrierungsschritts |
| Kalibrierung | Arduino → PC | `CAL,Ruhe,Maximum` | Aktuelle Kalibrierungswerte |
| Fehler | Arduino → PC | `ERR,Text` | Fehlermeldung |
| Kalibrierung starten | PC → Arduino | `CAL` | Kalibrierung einleiten |
| Einstellungen abfragen | PC → Arduino | `GET` | Gespeicherte Kalibrierungswerte anfordern |

## Parameteranpassung

Parameter am Anfang der Firmware:

| Konstante | Zweck |
|---|---|
| `ANGLE_MIN`, `ANGLE_MAX` | Endwinkel des Servos |
| `SERVO_SMOOTH` | Bewegungsglättung (kleiner = sanfter, Bereich 0,02–0,2) |
| `PRESS_ON`, `PRESS_OFF` | Ein- und Ausschaltschwellen für den Status „angespannt“, % |
| `DEADBAND` | Totzone nahe null, % |
| `ENV_ALPHA` | Glättung der Hüllkurve (kleiner = glatter, aber höhere Verzögerung) |
| `MIN_SPAN` | Minimaler Unterschied `Maximum − Ruhe` zur Annahme der Kalibrierung |

## Fehlerbehebung

| Problem | Was zu prüfen ist |
|---|---|
| `Permission denied` beim Verbinden | Benutzer zur Gruppe `dialout` hinzufügen und neu anmelden |
| Port erscheint nicht | `brltty` entfernen, Board neu anschließen, `ls /dev/ttyUSB*` prüfen |
| Fehler `Servo.h: No such file or directory` | Servo-Bibliothek im Bibliotheksverwalter der Arduino IDE installieren oder Arduino AVR Boards neu installieren |
| Servo bewegt sich nicht oder zuckt | Externe Stromversorgung, gemeinsame Masse mit Arduino und Pin `D9` prüfen; 470–1000 µF Kondensator hinzufügen |
| Keine Daten im Diagramm | Seriellen Monitor der Arduino IDE schließen, Baudrate 115200 prüfen |
| Kalibrierung wird abgelehnt | Elektrodenkontakt verbessern, Sensor 1–2 cm entlang des Muskels verschieben, stärker anspannen |
| Prozentsatz steigt beim Anspannen nicht | Kalibrierung erneut durchführen, Sensorposition prüfen |

## Projektstruktur

```text
├── arduino_firmware/
│   └── arduino_firmware.ino # Arduino-Firmware
├── python/
│   └── emg_monitor.py       # PC-Programm
├── docs/
│   └── demo.gif             # Systemdemonstration
└── README.md
```

## Einschränkungen

- Verwendet nur einen EMG-Kanal und eine Muskelgruppe.
- Die Steuerung basiert auf einer einfachen Kalibrierungsnormierung ohne 50-Hz-Netzbrummfilter oder Gestenerkennung.
- Die Kalibrierung hängt von der Elektrodenplatzierung und dem Hautzustand ab und muss nach jedem Umsetzen des Sensors wiederholt werden.

## Geplante Weiterentwicklungen

- Zweiter Kanal (Beuger und Strecker) zur Steuerung der Handgeschwindigkeit.
- Griffwechsel durch Ko-Kontraktion.
- Filterung von Netzbrummen und Erkennung abgefallener Elektroden.
- Datenaufzeichnung und Offline-Analyse (Fehlauslösungen, Reaktionslatenz).

## Lizenz

MIT

[↑ Nach oben / Sprachauswahl](#русский)