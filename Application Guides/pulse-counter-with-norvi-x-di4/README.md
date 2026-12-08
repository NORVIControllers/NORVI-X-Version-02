
# **NORVI X: Hardware Pulse Counter with X-DI4** 

### **1. Introduction** 

Many industrial sensors report their measurement as a _pulse train_ : a turbine or paddle-wheel flow meter, an energy meter with an S0 output, a tachometer or a rain gauge all emit one electrical pulse per fixed quantity of the measured variable. The information is carried by _how many_ pulses arrive and _how fast_ they arrive, so a controller must count edges without losing any of them. 

This tutorial builds a flow monitor on a NORVI X controller with an X-DI4 digital-input expansion module. A turbine flow sensor in a small pump loop produces pulses; the ESP32-S3 **PCNT (pulse counter) peripheral** counts them in hardware, a firmware task converts the counts into pulse frequency, flow rate (L/min) and accumulated volume (L), and the result is drawn on the onboard ST7789 TFT. 

### **2. System Architecture** 

The turbine sensor sits in the hydraulic loop driven by a circulation pump. Each rotor blade passing the pickup produces one pulse on the signal wire. The signal is wired to an X-DI4 input, reaches an ESP32-S3 GPIO, and is counted by PCNT without CPU involvement. The firmware reads the counter once per gate window and updates the display. 

|Turbine Flow Sensor<br>GND / 24V / SIG|pulse|X-DI4<br>IN1, DCOM|Exp.|NORVI X<br>ESP32-S3|SPI|ST7789TFT<br>flow, Hz, count,|
|---|---|---|---|---|---|---|
|pulse output||input stage||PCNT + glitch filter||volume, trend|


<img src="https://github.com/NORVIControllers/NORVI-X-Version-02/blob/main/docs/Images/P1.png" width="1000" alt="My image">

**_Figure 1:_** _Signal path from the turbine flow sensor through the X-DI4 to the PCNT unit and_display_ 

##### **2.1 Operational Sequence** 

1. **Peripheral isolation and display init.** On boot, the sketch drives the unused chip-selects on the shared SPI bus (W5500_CS, SD_CS) high so only the TFT answers, then starts the ST7789 and draws the static layout once. 

2. **PCNT configuration.** A PCNT unit is created with a glitch filter, one channel on the pulse GPIO that increments on rising edges only, and an accumulate-on-overflow watch-point pair that makes the counter effectively 32-bit. 

3. **Gate window.** Every 1 s the firmware latches the counter, subtracts the previous reading to get the pulses in that window, and measures the true elapsed time with the microsecond timer. 

4. **Conversion.** The window count is converted to frequency, flow rate and volume using the sensor K-factor (Section 3). 

5. **Display.** Only the numeric fields that changed are erased and redrawn, and a 60-sample flow trend is scrolled in a mini chart.  

##### **2.2 Hardware Components** 

**_Table 1:_** _Hardware used in the pulse-counter test rig_ 

|**Component**|**Role**|**Key details**|
|---|---|---|
|NORVI X<br>controller(ESP32-<br>S3)|Host controller|Dual-core MCU with PCNT peripheral, 2.0 in ST7789 TFT<br>(240_×_320), 24 V DC supply|
|NORVI X-DI4|Input<br>expansion|Four digital inputs (IN1–IN4) with a common terminal<br>(DCOM), mounted beside the controller on the expansion<br>bus|
|Turbine flow sensor|Pulse source|Three-wire sensor (GND,24V,SIG); K-factor 820 pulses per<br>litre in this build|
|Circulation pump|Flow generator|24V powered pump with its own display, plumbed in<br>series with the sensor to make a closed test loop|
|24 V DC supply|Power|Powers the controller and the flow sensor|

#### **2.3 Test Rig** 

Figure 2 shows the two field devices as wired for this tutorial, and Figure 3 shows the assembled bench. The pump pushes water through the brass fittings and the stainless-steel turbine sensor; the controller and X-DI4 are on the left of the bench. 

<!-- Start of picture text -->
24V<br>GND<br>GND 88:<br>24V—<br>SIG OUTLET<br>(a)  Turbine flow sensor: GND, 24V, SIG (b)  Circulation pump: mains A.C supply<br><!-- End of picture text -->

<img src="https://github.com/NORVIControllers/NORVI-X-Version-02/blob/main/docs/Images/P2.png" width="1000" alt="My image">

<img src="https://github.com/NORVIControllers/NORVI-X-Version-02/blob/main/docs/Images/P3.png" width="1000" alt="My image">

**_Figure 2:_** _Field devices of the test loop_ 

<img src="https://raw.githubusercontent.com/NORVIControllers/NORVI-X-Version-02/main/docs/Images/P4.jpeg" width="500" alt="Assembled test bench: pump, turbine sensor, NORVI X with X-DI4 and bench supply">

<img src="https://raw.githubusercontent.com/NORVIControllers/NORVI-X-Version-02/main/docs/Images/P4.jpeg" width="500" alt="Assembled test bench: pump, turbine sensor, NORVI X with X-DI4 and bench supply">


**_Figure 3:_** _Assembled test bench: pump, turbine sensor, NORVI X with X-DI4 and bench supply_ 

### **3. Pulse Counting: Method and Reasoning** 

#### **3.1 Why a Hardware Counter** 

There are three common ways to count pulses on a microcontroller: 

|**Method**|**Behaviour**|**Limitation**|
|---|---|---|
|Polling inloop()|Reads the pin repeatedly and detects<br>changes|Misses pulses whenever the loop is<br>busy, for example during a TFT<br>redraw or network call|
|GPIO<br>interrupt per<br>edge|ISR increments a counter on each<br>edge|Every pulse costs interrupt latency<br>and CPU time; jitter and lost counts<br>appear when other interrupts, flash<br>access or Wi-Fi activity delay the<br>ISR|

###### **_Table 2:_** _Comparison of pulse-counting methods_ 

|**Hardware**|Dedicated logic increments a|None at these rates: counting|
|---|---|---|
|**counter (PCNT)**|register on each edge|continues while the CPU is busy, and<br>an inputglitch filter is built in|

At the 700 Hz seen at full flow in this rig an ISR would usually cope, but a totalizer must be right _every_ time, and the margin shrinks as soon as a display, a touch controller and a network stack share the CPU. PCNT removes the timing dependency altogether: the firmware only has to read a number, and it can do so late or early without losing a pulse. 

##### **3.2 Counter Configuration Choices** 

- **Rising edge only.** The channel increments on the rising edge and holds on the falling edge, so one sensor pulse is one count. Counting both edges would double the count and halve the effective K-factor. 

- **Glitch filter.** The PCNT filter rejects any pulse shorter than a set time. Cable pick-up, relay switching and contact bounce produce spikes far narrower than a real sensor pulse (hundreds of microseconds at these frequencies), so a filter of a few microseconds suppresses noise without affecting the signal. The filter must stay well below half the shortest real pulse period. 

- **Accumulating overflow.** The raw PCNT register is 16-bit. With the accum_count option and watch-points at the limits, the driver adds the overflowed amount to a software accumulator inside its interrupt handler, so pcnt_unit_get_count() returns a continuous value instead of wrapping. 

- **Free-running counter, differenced.** The firmware never clears the counter. It stores the previous reading and subtracts. Reading and then clearing would leave a short interval in which an arriving pulse is erased; differencing is free of that race. 

##### **3.3 Conversion Equations** 

Let _Nw_ denote the number of pulses counted within a measurement window of duration ∆ _t_ , _Ntot_ the total number of pulses counted since startup, and _K_ the sensor K-factor in pulses per litre. 

|_f_=_Nw/_∆_t_|Pulse frequency (Hz)|(1)|
|---|---|---|
|_Q_L_/_s=_f/K_|Flow rate (L/s)|(2)|
|_Q_L_/_min= 60_×_(_f/K_)|Flow rate (L/min)|(3)|
|_V_=_Ntot/K_|Accumulated volume (L)|(4)|
|_K_cal=_N_cal_/V_ref|Calibrated K-factor (pulses/L)|(5)|

For this sensor, the nominal K-factor is _K_ = 820 pulses/L. For example, a flow rate of _Q_ = 51 _._ 59 L/min corresponds to a pulse frequency of: 

<!-- Start of picture text -->
51 . 5<br>9 ×  820  ≈  705 Hz (6)<br>f  =<br>60<br><!-- End of picture text -->

This agrees with the 705 Hz reading reported by the reference flow-monitoring application. 

##### **3.4 Gate Time, Resolution and Range** 

Counting pulses in a fixed window quantises the frequency to 1 _/_ ∆ _t_ . With ∆ _t_ = 1 s the smallest step is 1 Hz, which corresponds to 

<!-- Start of picture text -->
∆ Q  = 60 · 1  60<br>K 820<br><!-- End of picture text -->


###### _≈_ 0 _._ 073 L/min _._ 

A longer window improves resolution but slows the response; a shorter window responds faster but is noisier at low flow. One second is a practical compromise. The firmware divides by the _measured_ window length rather than assuming 1000 ms, so scheduler jitter does not bias the frequency. 

**_Table 3:_** _Expected frequency for a K-factor of 820 pulses/L_ 

|**Flow(L/min)**|**Frequency (Hz)**|**Pulsesper 1 s window**|
|---|---|---|
|5|68.3|about 68|
|10|136.7|about 137|
|27.9|381.3|about 381|
|51.59|705.1|about 705|

### **4. Hardware Assembly and Wiring** 

##### **4.1 Sensor to X-DI4** 

**_Table 4:_** _Flow sensor wiring to the X-DI4 (wire colours follow the photographs; confirm against your sensor datasheet)_ 

|**Sensor wire**|**Connect to**|**Function**|
|---|---|---|
|24V(red)|+24 V supply|Sensorpower|
|GND (black)|Supply 0 V and<br>X-DI4DCOM(pin 5)|Power return and common reference for the input|
|SIG(yellow)|X-DI4IN1(pin 1)|Pulse output into the input|

###### **Check the Signal Before Connecting** 

- **Know the output type.** Turbine sensors come with open-collector (NPN), PNP or pushpull outputs. The type decides whether the line idles low or high and whether the input needs a pull-up. 

- **Measure first.** With the pump running, probe SIG against GND with an oscilloscope or a multi-meter in frequency mode. You should see a clean, repeating waveform whose swing is within the X-DI4 input range, and a frequency that rises with pump speed. 

- **Water and electronics** Route all cables so a leak or a loose fitting cannot drip onto the 

##### **4.2 Mounting and Power** 

1. Switch off the 24 V supply before attaching expansion hardware. 

2. Mount the X-DI4 beside the NORVI X-CPU and press it onto the expansion connector until it latches (Figure 4). 

3. Wire the sensor as in Table 4 and connect the 24 V supply to the controller. 


NORVI X & X-DI4 Pulse Counter 

##### **4.3 Pin Allocation** 

**_Table 5:_** _GPIO allocation used by the sketch_ 

|**Function**|**GPIO**|**Notes**|
|---|---|---|
|Pulse input (PCNT edge<br>input)|PULSE_GPIO|GPIO that carries X-DI4IN1; set in the sketch.|
|SPI bus (MOSI / MISO /<br>SCLK)|IO11 / IO13 /<br>IO12|Shared across TFT, W5500 Ethernet and SD card<br>reader|
|TFT (CS / DC / RST)|IO45 / IO46 /<br>_−_1|ST7789 driven at 10 MHz; software reset avoids<br>conflict withTOUCH_INT|
|SPI chip-selectparks|IO1/IO42|W5500_CSandSD_CSdriven high at boot|

###### **Is the Pulse Line Reaching a GPIO?** 

PCNT can take it’s input from any ESP32-S3 GPIO through the GPIO matrix, but the pulse must arrive on a real GPIO. So, use the X-DI4 module for this demonstration, as this module use direct GPIO from the ESP32 

### **5. Arduino IDE Configuration and Libraries** 

##### **5.1 Board Settings** 

The sketch uses the PCNT driver API of ESP-IDF 5 (driver/pulse_cnt.h), so install **Arduino-ESP32 core 3.x** from the Boards Manager. Select ESP32S3 Dev Module and set the options below under **Tools** . 

**_Table 6:_** _Arduino IDE board settings for the pulse-counter sketch_ 

|**Setting**|**Value**|
|---|---|
|Board|ESP32S3 Dev Module|
|USB CDC On Boot|Enabled(for Serial Monitor output)|
|CPU Frequency|240MHz(WiFi)|
|Flash Mode / Size|QIO 80MHz / 16MB (128Mb)|
|Partition Scheme|Default 4MB withspiffs(1.2MB APP/1.5MB SPIFFS)|
|PSRAM|QSPI PSRAM|
|Upload Speed|921600|

##### **5.2 Required Libraries** 

**_Table 7:_** _Libraries used by the sketch_ 

|**Library**|**Header(s)**|**Purpose**|
|---|---|---|
|ESP-IDF PCNT driver|driver/pulse_cnt.h|Hardware pulse counting, glitch filter,|
|(bundled with the<br>core)||accumulating watch-points [1]|
|Adafruit GFX & ST7789|Adafruit_GFX.h,<br>Adafruit_ST7789.h|Text, rectangles and trend chart on the TFT [2]|

## **6. Firmware** 

##### **6.1 Design Notes** 

- **Counting is separate from sampling.** PCNT runs continuously; loop() wakes once per window to read the counter and update the display. A slow screen redraw therefore cannot lose pulses, it only delays the next read, and the measured window length absorbs the delay. 

- **Measured elapsed time.** esp_timer_get_time() gives microsecond timestamps. Dividing by the real window length keeps the frequency correct even if one iteration runs long. 

- **64-bit totals.** Session pulses are kept in a uint64_t so the totalizer cannot wrap in any realistic deployment. 

- **Display smoothing only.** The big flow figure uses a light exponential average so it does not flicker with the 1 Hz quantisation, while the frequency, pulse count and volume stay raw. The volume is never derived from the smoothed value. 

- **Shared SPI bus.** As on the other NORVI X sketches, the W5500 and SD chip-selects are parked high before SPI.begin(). 

##### **6.2 Walk-Through of the Key Routines** 

setupPcnt() Creates the unit, then the glitch filter, then one channel. The channel has an edge input but no level (control) input, which is the simplest single-direction counter. The edge actions encode the decision to count rising edges only. The watch-points at the two limits are what make the accum_count option work: each time the hardware register reaches a limit, the driver adds that span to a software total. 

loop() Waits until a full window has elapsed, then reads the counter once. Subtracting lastCount gives the pulses in that window, and the elapsed time is taken from the timer, not from the nominal window length. 

**Conversions** freqHz, flowLpm and volume are direct implementations of the equations in Section 3. Changing the sensor means changing only K_FACTOR. 

simPulses() Produces a slow sinusoidal flow and converts it to a pulse count, carrying the fractional remainder between windows so the long-run total is exact. 

drawValue() Erases only the rectangle of one field before redrawing it. Clearing the whole screen every second would flicker and would waste SPI time inside the sampling loop. 

### **7. Commissioning and Test Procedure** 

##### **7.1 Step 1: Verify the Display and Maths in Simulation** 

1. Set SIM_MODE to 1 and upload the sketch using the board settings in Section 5. 

2. Confirm the header reads FLOW MONITOR SIM and that the numbers move smoothly through the 0–50 L/min range (Figure 4). 

3. Check consistency on the screen: frequency divided by 820, multiplied by 60, must equal the flow reading, and the session volume must rise by roughly flow/60 litres each second. 

<img src="https://raw.githubusercontent.com/NORVIControllers/NORVI-X-Version-02/main/docs/Images/P5.jpeg" width="500" alt="NORVI X with X-DI4 running the flow monitor">

**_Figure 4:_** _NORVI X with X-DI4 running the flow monitor: live flow rate, pulse frequency, pulse count, session volume and trend_ 

##### **7.2 Step 2: Verify the Hardware Count with Real Pulses** 

1. Power off, wire the sensor as in Table 4, and confirm the signal with a meter or oscilloscope (Section 4). 

2. Set PULSE_GPIO to the correct pin, set SIM_MODE to 0 and upload. 

3. With the pump stopped, the frequency must read 0 Hz and stay at 0. A non-zero reading at no flow means noise is being counted; increase GLITCH_NS or improve the cable routing. 

4. Start the pump and confirm the frequency tracks the pump speed setting and that it agrees with the oscilloscope or meter reading. 

#### **7.3 Step 3: Calibrate the K-Factor** 

The datasheet K-factor is nominal; installation effects such as inlet turbulence and viscosity shift it slightly. Calibrate it against a reference volume: 

1. Restart the sketch so the session total is zero. 

2. Run the pump into a container of known volume _Vref_ (a calibrated bucket or a weighed quantity of water) and stop at the mark. 

3. Read the pulse total _Ncal_ (send it over Serial, or note the displayed volume _Vdisp_ ). 

4. Compute _K_ cal = _Ncal/Vref_ , or equivalently _K_ cal = 820 _× Vdisp/Vref_ , and set K_FACTOR to the result. 

5. Repeat at two flow rates; if the K-factor differs noticeably between them the sensor is outside its linear range at one end. 

### **8. Frequently Asked Questions**

**Q1. Why use the PCNT peripheral instead of a GPIO interrupt?**
PCNT counts edges in dedicated hardware, so counting continues while the CPU is busy with the TFT, Wi-Fi or flash access. An ISR would probably cope at the 700 Hz seen in this rig. For a totalizer, though, every pulse must be counted, and PCNT removes the dependence on interrupt latency (Section 3.1).

**Q2. Why does the sketch count rising edges only?**
One sensor pulse must equal one count. Counting both edges doubles the count and halves the effective K-factor. If the reading is about twice the expected value, check the edge actions first (Section 8).

**Q3. Which GPIO can I use as the pulse input?**
PCNT can take its input from any ESP32-S3 GPIO through the GPIO matrix, but the signal must reach a real GPIO. The X-DI4 is used here because its inputs connect directly to ESP32-S3 GPIOs. Set `PULSE_GPIO` to the pin that carries X-DI4 IN1 (Table 5).

**Q4. How do I choose the glitch filter value?**
It must reject noise spikes but stay well below half of the shortest real pulse period. At 705 Hz the period is about 1.4 ms and real pulses last hundreds of microseconds, so a few microseconds is safe. The hardware filter has an upper limit of roughly 12 µs on the ESP32-S3. If the count rises with the pump stopped, increase `GLITCH_NS` and improve the cable routing.

**Q5. Why is the flow reading quantised in steps of about 0.073 L/min?**
With a 1 s gate window the frequency resolution is 1 Hz, which is 60/820 ≈ 0.073 L/min. A longer window gives finer resolution but a slower response. A shorter window responds faster but is noisier at low flow (Section 3.4).

**Q6. How accurate is the K-factor on the datasheet?**
It is only nominal. Inlet turbulence, viscosity and installation effects shift it slightly. Calibrate against a known reference volume using Equation (5), and repeat at two flow rates to confirm the sensor is operating in its linear range (Section 7.3).

**Q7. Is the volume kept after a reset or power loss?**
No. The total is a session value and restarts from zero on every boot. If you need a persistent totalizer, save the pulse count periodically to non-volatile storage (for example NVS) and restore it at startup.

**Q8. How do I use a different sensor, such as an S0 energy meter or a rain gauge?**
Any sensor that outputs one pulse per fixed quantity works the same way. Change `K_FACTOR` to the sensor's pulses per unit (for example, an S0 meter rated at 1000 imp/kWh gives K = 1000 pulses/kWh) and update the unit labels on the display. Confirm that the output type (NPN, PNP or push-pull) and voltage level suit the X-DI4 input.


### **9. Troubleshooting** 

**_Table 8:_** _Troubleshooting guide for the pulse counter_ 

|**Symptom**|**Likely cause**|**Remedy**|
|---|---|---|
|Frequency<br>always 0 Hz<br>with flow|WrongPULSE_GPIO, no<br>sensor power, orSIG<br>wired to the wrong X-<br>DI4 terminal|Check 24 V at the sensor, verifySIGonIN1with a<br>meter, and confirm the GPIO against the<br>schematic|
|Count rises with<br>no flow|Noise or contact chatter<br>on the line|RaiseGLITCH_NS, shorten the signal cable,<br>separate it from mains and pump wiring, and<br>check theGND/DCOMconnection|
|Reading is about<br>double the<br>expected|Both edges counted,<br>or sensor produces<br>twopulsesper cycle|Confirm the channel increments on rising edges<br>only and that the K-factor matches the sensor<br>variant|
|Reading unstable at<br>low flow|1 Hz quantisation and<br>sensor minimum flow|Increase the window length or accept the<br>resolution limit; check the flow is above the<br>sensor’s minimum range|
|Flow reads high<br>but volume looks<br>right|Display smoothing lag|Expected: the large flow figure is averaged,<br>frequency and volume are raw|
|PCNT INIT FAILon<br>the display|Wrong core version or<br>invalid GPIO|Install Arduino-ESP32 core 3.x and select a valid,<br>unused GPIO|
|Display remains<br>black|Shared SPI bus<br>contention|ConfirmW5500_CS(IO1) andSD_CS(IO42) are<br>driven high beforeSPI.begin()|

### **References** 

- [1] Espressif Systems, “Pulse Counter (PCNT),” _ESP-IDF Programming Guide_ and _ESP32-S3 Technical Reference Manual_ , Pulse Count Controller chapter. [Online]. Available: https://docs.espressif.com/ projects/esp-idf/en/latest/esp32s3/api-reference/peripherals/pcnt.html 

- [2] Adafruit Industries, “Adafruit-GFX-Library” and “Adafruit-ST7735-Library” (ST7789 support), GitHub repository. [Online]. Available: https://github.com/adafruit/Adafruit-ST7735-Library 

- [3] NORVI, “NORVI X controller and X-DI4 expansion module,” ICONIC DEVICES. [Online]. Available: https://norvi.io

