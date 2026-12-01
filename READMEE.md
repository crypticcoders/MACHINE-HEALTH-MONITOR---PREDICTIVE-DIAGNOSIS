# MotorGuard — DC Motor Vibration Monitoring & Predictive Maintenance System

MotorGuard is an offline predictive maintenance prototype built to detect early mechanical faults in DC motors using an **STM32F103C8 (Blue Pill)** microcontroller, an **MPU-6050** accelerometer, a **Python/Scikit-Learn** signal processing pipeline, and a local **MotorGuard Diagnostic Dashboard**.

Instead of relying on continuous cloud internet or expensive industrial vibration analyzers, this system tracks vibration locally on the hardware and pairs it with offline spectral and machine learning analysis.

---

## Project Folder Structure

```text
├── README.md
├── stm32_vibration_monitor.ino      # STM32 C++ firmware for I2C reading, RMS math & LED alerts
├── vibration_ml_analysis.ipynb      # Google Colab notebook (FFT, feature extraction, Random Forest)
├── plots/
│   ├── a.png                        # Time-domain 3-axis acceleration waveforms (Normal vs. Imbalance)
│   ├── b.png                        # FFT frequency spectrum comparing Normal and Imbalance peaks
│   ├── c.png                        # Classification report & confusion matrix
│   └── d.png                        # Random Forest feature importance bar chart
└── website uxui/
    ├── a.png                        # Live fault simulation slider & controls
    ├── b.png                        # Motor Monitoring Dashboard (Normal operating state)
    ├── c.png                        # Vibration trend bar chart & Motor Health Feedback panel
    └── d.png                        # FastAPI Swagger API documentation (/docs)
```

---

## 1. Hardware Prototype (`stm32_vibration_monitor.ino`)

### How It Works
1. **Sensor Acquisition:** The **MPU-6050 IMU** reads 3-axis acceleration (`X, Y, Z`) over I2C (`100 kHz`) configured at a ±4g range.
2. **Gravity Removal (Dynamic RMS):** Static tilt/gravity creates a constant DC offset. To measure true mechanical shaking, the firmware subtracts the squared mean from the mean of squares across 64-sample batches (`variance = E[x²] - (E[x])²`) and computes the 3-axis dynamic RMS.
3. **Startup Auto-Calibration:** When powered on, the motor runs unloaded for a few seconds while the STM32 measures the healthy baseline RMS (`ref`) and automatically scales the fault thresholds (`0.35x` for Stopped, `1.40x` for Moderate Imbalance, and `2.20x` for Severe Fault).
4. **Watchdog & I2C Recovery:** An Independent Watchdog (`IWDG`, 4-second timeout) and automatic I2C bus reset protect the microcontroller from freezing due to motor switching noise.
5. **LED Fault Signaling:** The status LED on `PB14` communicates motor health directly without needing an external screen:
   - **Slow Blink:** Healthy operation
   - **Fast Blink:** Moderate shaft imbalance
   - **Solid ON:** Severe vibration fault
   - **Short Heartbeat Flash:** Motor stopped

### Pin Connections
| Component | STM32 Pin | Purpose |
| :--- | :--- | :--- |
| **MPU-6050 (SCL / SDA)** | `PB6` / `PB7` | I2C accelerometer data transfer |
| **L298N Motor Driver (ENA)** | `PA8` | Motor enable control |
| **L298N Motor Driver (IN1 / IN2)** | `PB12` / `PB13` | Motor direction control |
| **Status LED** | `PB14` | Visual fault severity indicator |

---

## 2. Signal Processing & Machine Learning (`vibration_ml_analysis.ipynb` & `plots/`)

To understand how mechanical faults behave in both time and frequency domains, we built a Python analysis pipeline in Google Colab (`100 Hz` sampling rate, `1-second` sliding windows with 50% overlap) across three motor conditions: **Normal**, **Imbalance**, and **Misalignment**.

- **Time-Domain Features:** Extracted per-axis **RMS** and **Variance** to capture overall vibration energy.
- **Frequency-Domain Features (FFT):** Applied Fast Fourier Transform (`rfft`) to extract the top 3 dominant frequency peaks per axis—showing a sharp `10 Hz` rotational peak and a `20 Hz` second-harmonic spike when rotor imbalance occurs.
- **Classifier:** Trained a **Random Forest Classifier** (`100` trees, `max_depth=10`) with an 80/20 stratified train-test split.

### Analysis Plots
| Time-Domain Waveforms | FFT Frequency Spectrum |
| :---: | :---: |
| ![Time Domain](plots/a.png) | ![FFT Spectrum](plots/b.png) |

| Confusion Matrix & Classification Report | Random Forest Feature Importance |
| :---: | :---: |
| ![Confusion Matrix](plots/c.png) | ![Feature Importance](plots/d.png) |

---

## 3. MotorGuard Web Dashboard & API (`website uxui/`)

Alongside the embedded hardware, we used a local **React (Vite)** frontend paired with a **FastAPI** backend to simulate vibration thresholds, monitor trends, and view recommended maintenance actions offline.

### Dashboard & API Views
- **Live Fault Simulation:** Allows adjusting simulated vibration levels (`g`) and toggling fault states to test threshold responses.
- **Motor Monitoring Dashboard:** Displays live acceleration magnitude (`0.19 g`), current condition (`NORMAL`), and warning severity (`LOW`).
- **Vibration Trend & Health Feedback:** Tracks recent vibration levels against the preset threshold (`0.30 g`) and displays actionable maintenance recommendations.
- **FastAPI Backend Docs:** Exposes local REST endpoints (`/docs`) for simulation controls and health state evaluation.

| Live Fault Simulation | Motor Monitoring Dashboard |
| :---: | :---: |
| ![Live Fault Simulation](website%20uxui/a.png) | ![Motor Monitoring Dashboard](website%20uxui/b.png) |

| Vibration Trend & Health Feedback | FastAPI Swagger Documentation |
| :---: | :---: |
| ![Vibration Trend and Feedback](website%20uxui/c.png) | ![FastAPI Docs](website%20uxui/d.png) |

---

## Key Challenges & Learnings
- **Motor Switching Noise:** Running a 12V DC motor through an L298N driver introduces electrical noise and physical vibrations on a breadboard setup, which can disturb I2C communication. Implementing common-ground wiring, decoupling capacitors, and firmware-level I2C bus recovery helped stabilize sensor readings.
- **Time vs. Frequency Insights:** Combining simple time-domain RMS on the microcontroller with FFT spectral plots in Python made it much easier to see how mechanical unbalance amplifies both vibration amplitude and harmonic frequencies.