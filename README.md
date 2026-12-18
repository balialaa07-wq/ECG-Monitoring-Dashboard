#  ECG Monitoring Dashboard | Python & C++

A real-time Electrocardiogram (ECG) monitoring dashboard implemented in two programming languages: **Python (PyQt5 + pyqtgraph)** and **C++ (Qt 6 + Qt Charts)**.

Both implementations share the same hardware setup and core functionalities, acquiring ECG signals from an **AD8232 ECG sensor** interfaced with an **Arduino Uno**.

The project explores two different software approaches to real-time biomedical signal acquisition, processing, and visualization.

Developed individually under **Wameedh Scientific Club**.

> ⚠️ **Educational project, not a medical device.** It is intended for learning and experimentation purposes only and must not be used for diagnosis or medical decision-making.

## 📸 Dashboard Preview

| Python Implementation | C++ Implementation |
|---|---|
| ![Python Dashboard](docs/python_dashboard.pdf) | ![C++ Dashboard](docs/Cpp_dashboard.pdf) |

## ✨ Features

- **Real-time ECG visualization:** Live sweeping ECG trace with an ECG-paper grid and an erasing wiper bar.
- **Heart Rate Monitoring:** BPM calculation using adaptive R-peak detection.
- **Leads-Off Detection:** Warning when an electrode is disconnected.
- **Digital Signal Filtering:** High-pass, low-pass, and notch filters to reduce baseline drift and unwanted noise.
- **Sampling Diagnostics:** Monitoring effective sampling frequency and data drop rate.
- **Two Operating Modes:**
  - **Live Mode:** Acquires ECG data from the Arduino through USB serial communication.
  - **Simulation Mode:** Generates synthetic ECG signals without requiring hardware.

##  Hardware Components

| Component | Description |
|---|---|
| AD8232 ECG Sensor | ECG signal acquisition module |
| Arduino Uno R3 | ATmega328P Microcontroller for signal acquisition |
| 3 Electrodes | ECG signal measurement |
| USB Cable | Serial communication between Arduino and PC |

**Sampling Frequency:** Approximately 200 Hz.

**Serial Communication:** 115200 baud.

### Serial Protocol

The Arduino transmits one line per sample using the following format:

```text
raw,leadsOff,beat,bpm

Example:
531,0,1,72
```

##  Signal Processing

The system applies the following processing steps:

1. **Signal Normalization:** Converts the 10-bit ADC readings into normalized values.
2. **High-Pass Filtering:** 0.5 Hz cutoff frequency to reduce baseline drift.
3. **Low-Pass Filtering:** 40 Hz cutoff frequency to attenuate high-frequency noise.
4. **Notch Filtering:** 50 Hz to reduce power-line interference.
5. **R-Peak Detection:** Adaptive thresholding with a refractory period.
6. **Heart Rate Calculation:** BPM estimation based on R-R intervals, followed by smoothing.

The Python implementation uses SciPy for digital filtering, while the C++ implementation uses manually implemented biquad filter sections without requiring an additional DSP library.

## 🐍 Python Implementation

**Technologies:**
- Python
- PyQt5
- pyqtgraph
- NumPy
- SciPy
- PySerial

### Installation

```bash
cd python

pip install pyqtgraph PyQt5 pyserial scipy numpy
```

### Running the Application

**Simulation Mode:**

```bash
python ecg_monitor.py --simulate
```

**Live Mode:**

```bash
python ecg_monitor.py --port COM3
```

For Linux/macOS:

```bash
python ecg_monitor.py --port /dev/ttyUSB0
```

## 💻 C++ Implementation

**Technologies:**
- C++17
- Qt 6
- Qt Widgets
- Qt Charts
- Qt Serial Port
- CMake

### Requirements

- Qt 6 with Widgets, Charts, and Serial Port modules.
- CMake 3.16 or newer.
- C++17-compatible compiler.
- Ninja build system (for the command below).

### Building the Project

```bash
cd cpp

cmake -S . -B build -G Ninja \
-DCMAKE_BUILD_TYPE=Release \
-DCMAKE_PREFIX_PATH=<path-to-Qt>/mingw_64

cmake --build build
```

### Running the Application

**Simulation Mode:**

```bash
build/ecg_monitor --simulate
```

**Live Mode:**

```bash
build/ecg_monitor --port COM3 --baud 115200
```

The C++ implementation uses an optimized chart update approach, reducing unnecessary redraw operations and improving visualization responsiveness.

## 🐍 Python vs C++

| Feature | Python | C++ |
|---|---|---|
| GUI Framework | PyQt5 | Qt 6 |
| Plotting Library | pyqtgraph | Qt Charts |
| Signal Filtering | SciPy | Manual biquad filters |
| Serial Communication | PySerial | Qt Serial Port |
| Programming Standard | Python | C++17 |
| Operating Modes | Live & Simulation | Live & Simulation |

Both implementations provide the same core functionalities while using different libraries and approaches to achieve real-time ECG monitoring.

## 📁 Project Structure

```text
ECG-Monitoring-Dashboard/
│
├── arduino/
│   └── ecg_monitor.ino
│
├── python/
│   └── ecg_monitor.py
│
├── cpp/
│   ├── ecg_monitor.cpp
│   └── CMakeLists.txt
│
├── docs/
│   ├── python_dashboard.jpg
│   └── cpp_dashboard.jpg
│
├── LICENSE
└── README.md
```

##  Troubleshooting

- **Cannot open the serial port:** Close the Arduino Serial Monitor and verify the selected port.
- **LEADS OFF warning:** Check electrode connections and cable placement.
- **Low sampling frequency:** Verify the serial baud rate (115200) and Arduino configuration.
- **CMake cannot find Qt:** Check the Qt installation path and ensure the required modules are installed.

##  Future Improvements

- Controlled performance comparison between Python and C++.
- Heart Rate Variability (HRV) analysis using RMSSD.
- Paced-breathing and biofeedback functionality.
- Further improvements to signal processing and real-time visualization.

## 📜 License

This project is distributed under the MIT License. See the [LICENSE](License) file for details.

---

**Developed with curiosity and a passion for Biomedical Engineering, Embedded Systems, and Software Development.** 
