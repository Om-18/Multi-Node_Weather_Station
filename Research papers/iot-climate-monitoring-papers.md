# Comprehensive Compendium of Research Papers: IoT Climate Monitoring & Environmental Systems

**Notebook Context:** IoT Climate Monitoring Framework  
**Scope:** In-Depth Summaries & Technical Breakdown of Sources `1.pdf` through `15.pdf`  

---

## Executive Summary & Collection Overview

This compendium provides a detailed analysis of the fifteen research papers (`1.pdf` through `15.pdf`) comprising the **IoT Climate Monitoring Framework** collection. Together, these papers span a multi-layered ecosystem for environmental sensing, urban climate analysis, disaster mitigation, atmospheric physics, and big data management.

The collection covers four core technological pillars:
1. **Low-Cost Hardware & Edge Sensor Platforms:** Microcontroller-based weather and air quality monitoring stations (Arduino, ESP32, Raspberry Pi, NodeMCU, NanoSatellites).
2. **Communication & Real-Time Messaging Protocols:** MQTT, CloudMQTT, WebSockets, HTTP/REST APIs, GSM, and LoRa for low-latency transmission.
3. **Data Management & Storage Architectures:** Time-series databases (Apache IoTDB), NoSQL document stores (MongoDB vs. Document-Based MySQL), and Edge-Fog-Cloud multi-tier continuum architectures.
4. **Analytics, Remote Sensing & Applied AI:** Machine learning (KNN, Adaptive Random Forest), satellite remote sensing (Copernicus Sentinel-5P, NASA MODIS/HAQAST), and empirical climate modeling.

---

## Summary Reference Table

| Source | Paper Title | Lead Author(s) | Venue / Journal (Year) | Key Technologies / Focus |
| :--- | :--- | :--- | :--- | :--- |
| **1.pdf** | IOT Based Climate Monitoring System | M. A. Muslim et al. | IOP Conf. Ser. Earth Environ. Sci. (2021) | Raspberry Pi, GSM, Rural disaster mitigation (Sumberbrantas) |
| **2.pdf** | Advances in real time smart monitoring of environmental parameters using IoT and sensors | T. L. Narayana et al. | Heliyon (2024) | Arduino Uno, Multi-sensor array (Air, Water, Soil), Web/SMS |
| **3.pdf** | Integrating IoT and Smart Sensors for Ecosystem and Carbon Sequestration Monitoring | H. Pourrahmani et al. | Energy Reports (2025) | Carbon Sequestration, Direct Air Capture (DAC), AI Analytics |
| **4.pdf** | IoT and Machine Learning for Identifying Correlation between Factors Causing Climate Change | G. Sharma & B. Bade | J. Electron. Inf. Syst. (2020) | Mt. Everest snowfall monitoring, Trigonometric IR sensing, KNN |
| **5.pdf** | Design and realization of nano satellite cube for high precision atmosphere measurement | A. Gaga et al. | Results in Engineering (2022) | 3D-printed NanoSatellite Cube (40 km altitude), Atmospheric profiling |
| **6.pdf** | Using Satellite Data to Track Progress on Environmental Health and Climate Change | S. C. Anenberg et al. | GeoHealth (2020) | NASA HAQAST Indicators, Satellite remote sensing, Public Health |
| **7.pdf** | Empirical Assessment of Climate Drivers, Solar Variability, and Model Biases | N. Scafetta | Gondwana Research (2026) | Holocene temperature, TSI composites, CMIP6 evaluation, UHI biases |
| **8.pdf** | An IoT-Based Hybrid Model for Weather Station and Air Quality Monitoring | B. Suresh et al. | Int. J. Comput. Eng. Technol. (2025) | ESP32-WROOM, Solar power, Telegram alerts, Air Quality |
| **9.pdf** | An IoT-Based Alarm Air Quality Monitoring System | S. N. Azemi et al. | J. Phys. Conf. Ser. (2021) | NodeMCU, CloudMQTT, Node-RED, Android App, Audible/Visual Alarms |
| **10.pdf** | An Edge-Fog-Cloud Architecture of Streaming Analytics for Internet of Things Applications | H. Cao & M. Wachowicz | Sensors (2019) | 3-Tier Continuum, RethinkDB, Agglomerative Clustering, Adaptive Random Forest |
| **11.pdf** | Spatio-Temporal Analysis and Forecasting of Atmospheric Pollutants Using Copernicus Sentinel-5P | A. Nakhjiri & A. A. Kakroodi | Ecological Informatics (2024) | Sentinel-5P VCD, Industrial clusters (Tehran), Exponential smoothing |
| **12.pdf** | Real-time interaction on the web: how Web Sockets change application performance | D. Sereda | Int. J. Eng. Comput. Sci. (2025) | WebSocket protocol, Latency reduction, TermILab remote systems |
| **13.pdf** | Apache IoTDB: A Time Series Database for IoT Applications | C. Wang et al. | Proc. ACM Manag. Data / SIGMOD (2023) | Time-series DB, TsFile encoding, Edge-cloud sync, High throughput |
| **14.pdf** | Data Ingestion and Stream Processing Framework for Smart City Traffic and Environmental Monitoring | JATIT Research Group | J. Theor. Appl. Inf. Technol. (2025) | Smart city data streams, AQI, Traffic & pollution parameters |
| **15.pdf** | A Comparative Study of MongoDB and Document-Based MySQL for Big Data Application Data Management | C. A. Győrödi et al. | Big Data Cogn. Comput. (2022) | MongoDB vs Document MySQL, CRUD benchmarks, BSON/JSON performance |

---

## Detailed Paper Breakdown

### Paper 1 (`1.pdf`): IOT Based Climate Monitoring System
* **Title:** IOT Based Climate Monitoring System
* **Authors:** Muhammad Aziz Muslim, Raden Arief Setyawan, Achmad Basuki, Angger Abdul Razak, Fakhriy P Hario, Edward Fernando (Universitas Brawijaya, Malang, Indonesia)
* **Publication Venue:** IOP Conference Series: Earth and Environmental Science, Vol. 746, 012044 (2021)
* **Core Objective:** Design and deployment of an IoT weather station for rural disaster mitigation in Sumberbrantas village, Indonesia—an area highly vulnerable to landslides, floods, and destructive strong winds.
* **System Hardware & Architecture:**
  * **Processing Core:** Raspberry Pi Single Board Computer (SBC).
  * **Sensors:** Anemometer (wind speed), Wind Direction sensor, Rain Gauge (rainfall rate), DHT sensor (temperature & humidity), Barometric Pressure sensor.
  * **Telemetry:** GSM module transmitting data every 5 minutes to prevent power waste.
  * **Cloud Storage:** Remote web server with MySQL database accessed via RESTful APIs and displayed on a client web dashboard.
* **Key Findings & Results:**
  * Successfully demonstrated continuous, reliable 5-minute sampling and transmission intervals under harsh rural conditions.
  * Generated hourly real-time dashboard updates for local residents to track wind speed spikes, barometric pressure drops, and rainfall accumulation for early warning.

---

### Paper 2 (`2.pdf`): Advances in real time smart monitoring of environmental parameters using IoT and sensors
* **Title:** Advances in real time smart monitoring of environmental parameters using IoT and sensors
* **Authors:** T. Lakshmi Narayana, C. Venkatesh, Ajmeera Kiran, Chinna Babu J, Adarsh Kumar, Surbhi Bhatia Khan, Ahlam Almusharraf, Mohammad Tabrez Quasim
* **Publication Venue:** Heliyon (Elsevier), Vol. 10, e28195 (2024)
* **Core Objective:** Comprehensive, multi-domain environmental monitoring platform monitoring air quality, water quality, soil condition, and meteorological parameters independently of official forecasting agencies.
* **System Hardware & Architecture:**
  * **Processing Unit:** Arduino Mega 1280 / Uno microcontroller.
  * **Sensors Integrated:**
    * *Atmosphere/Weather:* DHT11 (Temp/Humidity), BMP280 (Atmospheric Pressure), Raindrop Sensor, Ultrasonic Rain Gauge (HC-SR04).
    * *Air Quality/Gas:* MQ2 (Combustible Gas/LPG/Smoke), MQ135 (Hazardous Air Quality/CO2/Ammonia).
    * *Water & Soil:* 3-in-1 Soil Moisture & Light sensor, pH sensor, SEN0189 Turbidity sensor, Anemometer.
  * **Communication & Output:** ESP8266 Wi-Fi module sending data to an HTTP/PHP web server, SIM800 GSM module for emergency SMS alerts, 20x4 Alphanumeric LCD, and Piezo Buzzer.
* **Key Findings & Results:**
  * Validated complete system integration with continuous experimental field logging at KLM College of Engineering for Women, Kadapa, India.
  * Recorded real-time parameters (e.g., temperatures up to 38°C, humidity 38–43%, air quality 91–94 ppm, water pH 5–7, turbidity up to 65,158 NTU).
  * Provided automatic local buzzer alarms and remote SMS alerts whenever safety thresholds were exceeded.

---

### Paper 3 (`3.pdf`): Integrating IoT and Smart Sensors for Ecosystem and Carbon Sequestration Monitoring
* **Title:** Integrating IoT and Smart Sensors for Ecosystem and Carbon Sequestration Monitoring (Energy Reports Review)
* **Authors:** Hossein Pourrahmani, Masoud Talebi Amiri, Hossein Madi, Owusu Jerry
* **Publication Venue:** Energy Reports (Elsevier), Vol. 13, pp. 5952–5967 (2025)
* **Core Objective:** Review and strategic framework for leveraging IoT networks, smart biosensors, and artificial intelligence to monitor fragile ecosystems, agricultural carbon fluxes, and industrial Carbon Capture, Utilization, and Storage (CCUS) / Direct Air Capture (DAC) sites.
* **Key Technical Concepts:**
  * **Ecosystem IoT Layers:** General-purpose data loggers $\rightarrow$ Long-distance Wireless Sensor Networks (WSNs) $\rightarrow$ Ecosystem Information Systems.
  * **Carbon Sequestration Monitoring:** Real-time tracking of CO2 concentrations, atmospheric pressure, temperature, isotope ratios ($\delta^{13}\text{C}$), soil organic carbon, and ocean twilight zone carbon fluxes.
  * **AI & Machine Learning Integration:** Using predictive analytics and anomaly detection algorithms to identify containment leaks, optimize Direct Air Capture (DAC) with Solid Oxide Electrolysis Cells (SOEC), and adjust operational parameters dynamically.
* **Key Insights:**
  * Smart sensors transform CCUS from passive storage into an actively managed, verifiable process, lowering ecological risks and building public trust.

---

### Paper 4 (`4.pdf`): IoT and Machine Learning for Identifying Correlation between Factors Causing Climate Change
* **Title:** IoT and Machine Learning for Identifying Correlation between Factors Causing Climate Change
* **Authors:** Gajendra Sharma, Birat Bade (Kathmandu University, Nepal)
* **Publication Venue:** Journal of Electronic & Information Systems, Vol. 2, Issue 1, pp. 10–13 (April 2020)
* **Core Objective:** Investigate the impacts of global warming and carbon emissions on Mount Everest and Himalayan glaciers by establishing an IoT sensing framework combined with Machine Learning correlation modeling.
* **System Design & Methodology:**
  * **Sensor Nodes:** Deployed in two distinct zones: Mountain Belts (high altitude) and Residential Areas (trekkers and local populations).
  * **Parameters Tracked:** Ambient temperature, atmospheric carbon (parts per million), and net snowfall.
  * **Trigonometric Snowfall Measurement:** Net snowfall ($\Delta s$) is calculated using Infrared sensors measuring snow surface angles:
    $$\Delta s = y_0 - \frac{x}{\tan(\theta_1)}$$
  * **Machine Learning Pipeline:** K-Nearest Neighbors (KNN) regression algorithm trained with temperature and carbon emission levels as input features to predict average snowfall levels.
* **Significance:** Provides a quantitative methodology for environmental agencies to set carbon emission quotas for mountaineering, trekking, and local residential activities in fragile alpine zones.

---

### Paper 5 (`5.pdf`): Design and realization of nano satellite cube for high precision atmosphere measurement
* **Title:** Design and realization of nano satellite cube for high precision atmosphere measurement
* **Authors:** Ahmed Gaga, Omar Diouri, Mohammed Ouazzani Jamil (Sultan Moulay Sliman University & Private University of Fez, Morocco)
* **Publication Venue:** Results in Engineering (Elsevier), Vol. 14, 100406 (2022)
* **Core Objective:** Design, fabrication, orbital launching, and experimental deployment of a custom NanoSatellite Cube dedicated to high-precision vertical atmospheric profiling up to 40 km altitude.
* **Engineering Architecture:**
  * **Mechanical Structure:** Lightweight, custom 3D-printed chassis engineered to withstand extreme thermal gradients and mechanical forces during high-altitude launch.
  * **Electronics Core:** Custom Printed Circuit Board (PCB) incorporating high-precision sensors for temperature, barometric pressure, and atmospheric $\text{CO}_2$ concentration.
  * **Deployment:** Successfully launched into the stratosphere/mesosphere (up to 40 km) in collaboration with the KSF Space Organization in 2019.
* **Key Findings:**
  * Empirically confirmed standard atmospheric lapse rates ($6.5^\circ\text{C}$ drop per 1,000 m altitude) up to the tropopause/stratopause.
  * Demonstrated that open-source nano-satellite platforms offer viable, low-cost alternatives to ground weather balloons and expensive orbital satellites.

---

### Paper 6 (`6.pdf`): Using Satellite Data to Track Progress on Environmental Health and Climate Change
* **Title:** Using Satellite Data to Track Progress on Environmental Health and Climate Change: NASA HAQAST Indicators Tiger Team
* **Authors:** Susan C. Anenberg et al. (21 co-authors across NASA Goddard, Columbia Univ., Harvard T.H. Chan, George Washington Univ., UNC, C40 Cities)
* **Publication Venue:** GeoHealth (AGU), Vol. 4, Issue 7, e2020GH000270 (2020)
* **Core Objective:** Synthesize outcomes from the NASA Health and Air Quality Applied Sciences Team (HAQAST) "Indicators" Tiger Team, translating satellite remote sensing datasets into operational environmental health indicators for civil society stakeholders (e.g., The Lancet Countdown, WHO).
* **Key Satellite Products & Indicators:**
  * **Air Pollution Burden:** Satellite-derived surface fine particulate matter ($\text{PM}_{2.5}$ from MODIS/MISR), tropospheric $\text{NO}_2$ columns (OMI/TROPOMI), and surface ozone ($\text{O}_3$).
  * **Climate & Ecosystem Indicators:** Urban green space exposure using MODIS Normalized Difference Vegetation Index (NDVI) across 467 global megacities; allergenic pollen seasonality tracking; wildfire smoke plume tracking.
* **Impact:** Established a standardized framework connecting satellite observations with global public health policy, enabling high-resolution global health tracking across cities lacking ground monitoring networks.

---

### Paper 7 (`7.pdf`): Empirical Assessment of Climate Drivers, Solar Variability, and Model Biases
* **Title:** Empirical Assessment of Climate Drivers, Solar Variability, and Model Biases (Gondwana Research Review)
* **Authors:** Nicola Scafetta (University of Naples Federico II, Italy)
* **Publication Venue:** Gondwana Research (Elsevier), Vol. 152, pp. 92–128 (2026)
* **Core Objective:** Critical empirical evaluation of surface land/ocean temperature records, satellite tropospheric readings, Total Solar Irradiance (TSI) reconstructions, and natural climate oscillations versus CMIP6 Global Climate Models (GCMs).
* **Key Findings & Analysis:**
  * **Model Warming Bias:** CMIP6 models systematically overestimate tropospheric warming trends compared to satellite measurements (UAH, RSS) and homogenized surface series.
  * **Urban Heat Island (UHI) Contamination:** Demonstrates that uncorrected urban blending in land surface temperature stations introduces an artificial warming bias into global gridded datasets.
  * **Natural Oscillations:** Highlights the dominant role of multi-decadal natural cycles (60-year Astro-climatic cycle, Atlantic Multidecadal Oscillation - AMO, Pacific Decadal Oscillation - PDO) and solar variability in shaping Holocene temperature variations.

---

### Paper 8 (`8.pdf`): An IoT-Based Hybrid Model for Weather Station and Air Quality Monitoring
* **Title:** An IoT-Based Hybrid Model for Weather Station and Air Quality Monitoring
* **Authors:** B. Suresh, K. Vasudevan, K. Lokesh, U. Anandhakrishnan, U. Nikhil, M. Vignesh, C S. Muhammed Saheer
* **Publication Venue:** International Journal of Computer Engineering and Technology (IJCET), Vol. 16, Issue 2, pp. 242–249 (2025)
* **Core Objective:** Low-cost, autonomous, solar-powered hybrid IoT weather station and air quality assessment unit designed for remote, off-grid deployments and smart agriculture.
* **Hardware & Technical Implementation:**
  * **Microcontroller:** ESP32-WROOM (MicroPython firmware) with built-in Wi-Fi and Bluetooth.
  * **Sensors:** DHT11 (temp & humidity), BMP280 (pressure & altitude), MQ-135 (air quality/hazardous gases), Light Dependent Resistor (LDR for ambient light), Rain sensor.
  * **Power System:** Photovoltaic solar panel with charge controller and rechargeable battery buffer.
  * **User Interface:** Local 16x2 I2C LCD, cloud data dashboard transmission, and automated Telegram bot instant notifications.
* **Key Results:** Achieved completely self-sustaining off-grid operation with minimal power draw and direct smartphone alerts for agricultural microclimate management.

---

### Paper 9 (`9.pdf`): An IoT-Based Alarm Air Quality Monitoring System
* **Title:** An IoT-Based Alarm Air Quality Monitoring System
* **Authors:** Saidatul Norlyana Azemi, Koay Wei Loon, Amiza Amir, Massila Kamalrudin (Universiti Malaysia Perlis)
* **Publication Venue:** Journal of Physics: Conference Series, Vol. 1755, 012035 (2021)
* **Core Objective:** Design and experimental validation of an indoor/outdoor air quality monitoring system equipped with real-time MQTT message broker, visual/audible alarms, and Android mobile integration.
* **Architecture & Hardware:**
  * **Core MCU:** NodeMCU (ESP8266 Wi-Fi board).
  * **Sensor Suite:** MQ7 (Carbon Monoxide - CO), MQ135 (Air Quality/$\text{CO}_2$), DSM501A (Optical Dust / $\text{PM}_{2.5}$ particle counter), DHT22 (Temperature & Humidity), ADS1115 ADC converter.
  * **Communication & Middleware:** CloudMQTT broker managing publish/subscribe channels, Node-RED dashboard for desktop visualization, and dedicated Android application.
  * **Alert System:** Physical Red LED and Piezo Buzzer triggered immediately when gas/dust thresholds are crossed.
* **Experimental Validation:**
  * *Fire/Temp Test:* Candle flame test elevated temperature from 32°C to 34°C, triggering "High" temperature alerts.
  * *Dust Test:* Talc-based powder increased dust reading from 471 to 8,684 $\text{pcs}/0.01\text{cf}$, accurately triggering Node-RED and Android hazard indicators.
  * *CO Test:* Joss stick smoke raised CO levels from 10 ppm to 76 ppm, shifting status from "Normal" to "Danger".

---

### Paper 10 (`10.pdf`): An Edge-Fog-Cloud Architecture of Streaming Analytics for Internet of Things Applications
* **Title:** An Edge-Fog-Cloud Architecture of Streaming Analytics for Internet of Things Applications
* **Authors:** Hung Cao, Monica Wachowicz (People in Motion Lab, University of New Brunswick, Canada)
* **Publication Venue:** Sensors (MDPI), Vol. 19, Issue 16, 3594 (2019)
* **Core Objective:** Propose a 3-tier Edge-Fog-Cloud continuum streaming architecture designed to handle continuous IoT data streams, balancing real-time low latency at the edge with complex diagnostic and predictive machine learning across fog and cloud layers.
* **3-Tier Functional Decomposition (Smart Parking Case Study in Saint John, Canada):**
  1. **Edge Node (Raspberry Pi):** Data Ingestion, Data Cleaning, Data Filtering, and Data Contextualization. Attaches real-time `Occupied` event labels to raw sensor tuples.
  2. **Fog Node (Commodity Server):** In-memory RethinkDB database using ReQL queries for changefeed detection. Calculates `Empty` parking duration events, aggregates frequency matrices, and runs Principal Component Analysis (PCA) + Agglomerative Hierarchical Clustering (HAC).
  3. **Cloud Node (Compute Canada Cloud):** Stream analytics running the Adaptive Random Forest (ARF) machine learning algorithm for real-time predictive occupancy classification.
* **Key Performance Results:**
  * ARF classifier achieved 91.53% mean accuracy and a Kappa score of 0.8027 on incoming continuous streams.
  * Edge/Fog offloading drastically reduced cloud bandwidth and storage overhead while discovering temporal parking under-utilization patterns.

---

### Paper 11 (`11.pdf`): Spatio-Temporal Analysis and Forecasting of Atmospheric Pollutants Using Copernicus Sentinel-5P
* **Title:** Spatio-Temporal Analysis and Forecasting of Atmospheric Pollutants Using Copernicus Sentinel-5P Satellite and In-Situ Observations
* **Authors:** Armin Nakhjiri, Ata Abdollahi Kakroodi (University of Tehran, Iran)
* **Publication Venue:** Ecological Informatics (Elsevier), Vol. 80, 102504 (2024)
* **Core Objective:** Multi-year spatio-temporal mapping and forecasting of 5 major atmospheric pollutants ($\text{SO}_2$, $\text{NO}_2$, $\text{O}_3$, $\text{HCHO}$, $\text{CO}$) across industrial clusters in Tehran Province, Iran (2019–2021) combining spaceborne Sentinel-5P TROPOMI data and ground-based in-situ measurements.
* **Methodology & Analytical Pipeline:**
  * **Remote Sensing Data:** Monthly Vertical Column Density (VCD) products from Sentinel-5P TROPOMI.
  * **Industrial Cluster Analysis:** Mapped emissions across 6 major industrial categories: Refineries, Power Plants, Cement/Concrete, Lime/Plaster, Steel, and Asphalt/Sand.
  * **Time-Series Forecasting:** Applied Holt-Winters Exponential Smoothing and ARIMA models to predict pollutant trajectories up to 2025.
* **Key Findings:**
  * Refineries were identified as the highest emitters of $\text{NO}_2$, $\text{CO}$, $\text{HCHO}$, and $\text{O}_3$.
  * Power plants utilizing mazut fuel exhibited severe $\text{SO}_2$ concentrations ($4.44 \times 10^{-4}\text{ mol/m}^2$).
  * Predictive models project a continuous upward trajectory for $\text{NO}_2$ and $\text{SO}_2$ through 2025 across all industrial clusters.

---

### Paper 12 (`12.pdf`): Real-time interaction on the web: how Web Sockets change application performance
* **Title:** Real-time interaction on the web: how Web Sockets change application performance
* **Authors:** Danylo Sereda (Agiloft, California, USA)
* **Publication Venue:** International Journal of Engineering and Computer Science (IJECS), Vol. 14, Issue 5, pp. 27229–27233 (May 2025)
* **Core Objective:** Comparative performance investigation of the WebSocket protocol versus traditional HTTP communication techniques (AJAX, short/long polling) for high-frequency, full-duplex IoT and web applications.
* **Technical Insights & Architectural Evaluation:**
  * **Header Overhead Reduction:** WebSockets require HTTP handshake framing only once during initialization. Subsequent frame exchanges eliminate large HTTP request/response headers, reducing payload overhead to just a few bytes.
  * **Full-Duplex Communication:** Eliminates client-polling bottlenecks, enabling servers to push instantaneous telemetry data to client dashboards without delay.
  * **Case Study (TermILab):** Refactored a legacy Java Applet remote laboratory equipment control system into an HTML5 + WebSocket architecture over standard TCP ports (80/443), solving firewall traversal issues and dramatically lowering CPU/bandwidth overhead.

---

### Paper 13 (`13.pdf`): Apache IoTDB: A Time Series Database for IoT Applications
* **Title:** Apache IoTDB: A Time Series Database for IoT Applications
* **Authors:** Chen Wang, Shaoxiong Song, et al. (Tsinghua University)
* **Publication Venue:** Proceedings of the ACM on Management of Data (Proc. ACM Manag. Data / SIGMOD), Vol. 1, No. 2, Article 195 (June 2023)
* **Core Objective:** Design and implementation of Apache IoTDB, an open-source, highly performant time-series database management system tailored specifically to IoT time-series data characteristics (high ingestion rates, deep tree hierarchies, schema volatility, and resource-constrained edge devices).
* **Core Technological Innovations:**
  * **TsFile File Format:** Custom columnar storage format supporting high compression ratios (SNAPPY, GZIP, Gorilla encoding) and fast chunk-level statistics skipping.
  * **Tree-Based Time Series Model:** Models device-sensor relationships naturally using a hierarchical path structure (e.g., `root.sg.device.sensor`).
  * **Engine Architecture:** Provides write-ahead logging (WAL), memtables, and out-of-order data handling (vector/sequence flushing).
  * **Edge-Cloud Seamless Sync:** Enables lightweight embedded IoTDB deployments on edge devices to synchronize compressed TsFiles directly to cloud IoTDB instances.
* **Performance Benchmark:** Outperforms traditional relational databases and generalized time-series stores (InfluxDB, OpenTSDB, Cassandra) in write throughput, storage footprint, and complex time-window query latency.

---

### Paper 14 (`14.pdf`): Data Ingestion and Stream Processing Framework for Smart City Traffic and Environmental Monitoring
* **Title:** Data Ingestion and Stream Processing Framework for Smart City Traffic and Environmental Monitoring
* **Authors:** Journal of Theoretical and Applied Information Technology Research Group
* **Publication Venue:** Journal of Theoretical and Applied Information Technology (JATIT), Vol. 103, No. 12, pp. 1–12 (June 2025)
* **Core Objective:** Standardized data model, ingestion pipeline, and stream processing architecture for low-latency smart city traffic control and environmental monitoring.
* **Dataset Parameter Standardization Table:**

| Parameter Name | Description | Format / Units | Sensor / Device Source |
| :--- | :--- | :--- | :--- |
| **Timestamp** | Data collection time | ISO 8601 string | System Clock |
| **Vehicle Speed** | Speed of passing vehicles | $\text{km/h}$ | Radar Sensor / Traffic Camera |
| **Vehicle Count** | Number of vehicles per interval | Integer Count | Inductive Loop / Camera |
| **Congestion Level** | Traffic congestion rating | Scale (1–10) | Analytics Radar |
| **Traffic Light Status** | Signal status | Binary (0=Red, 1=Green) | Traffic Controller |
| **Lane Occupancy** | Percentage of lane filled | $\%$ | Inductive Loop |
| **Air Quality Index** | Real-time Air Quality Index | AQI Value (0–500) | $\text{CO}_2$/$\text{NO}_2$ Environmental Sensor |
| **Temperature** | Ambient temperature | $^\circ\text{C}$ | Thermometer / DHT Sensor |
| **Humidity** | Relative humidity level | $\%$ | Hygrometer |
| **Pollution Level** | Particulate concentration | $\mu\text{g/m}^3$ | $\text{PM}_{2.5}$ / $\text{PM}_{10}$ Sensor |

* **Stream Processing Layer:** Outlines the Edge-to-Cloud flow enabling sub-second decision making for dynamic traffic signal adjustment and municipal pollution management.

---

### Paper 15 (`15.pdf`): A Comparative Study of MongoDB and Document-Based MySQL for Big Data Application Data Management
* **Title:** A Comparative Study of MongoDB and Document-Based MySQL for Big Data Application Data Management
* **Authors:** Cornelia A. Győrödi, Diana V. Dumşe-Burescu, Doina R. Zmaranda, Robert Ş. Győrödi (University of Oradea, Romania)
* **Publication Venue:** Big Data and Cognitive Computing (MDPI), Vol. 6, Issue 2, 49 (2022)
* **Core Objective:** Quantitative empirical benchmark comparing response times and execution complexity of CRUD operations (Create, Read, Update, Delete) and complex multi-join aggregation queries in MongoDB (v4.4) versus Document-Based MySQL (v8.0 X DevAPI) across datasets up to 100,000 records.
* **Experimental Benchmarking Results:**
  * **Inserts & Updates:** MongoDB consistently outperformed Document-Based MySQL for bulk write operations due to its native BSON engine and efficient indexing structures.
  * **Soft Deletes:** MongoDB achieved lower execution times using its optimized `updateMany()` method.
  * **Selection / Read Queries:** Document-Based MySQL demonstrated slightly superior performance for complex single/multiple join queries (`fields()`, `groupBy()`), benefiting from MySQL's mature relational query optimizer.
* **Developer Recommendation:** MongoDB is preferred for write-heavy, highly flexible document ingestion; Document-Based MySQL is ideal for teams transitioning from legacy relational MySQL who require document flexibility alongside powerful SQL-style aggregation and joining capabilities.

---

## Technical Cross-Synthesis Across the 15 Papers

```
+-----------------------------------------------------------------------------------+
|                        IOT CLIMATE MONITORING FRAMEWORK                           |
+-----------------------------------------------------------------------------------+
|                                                                                   |
|  1. EDGE SENSING & HARDWARE PLATFORMS                                             |
|     - Microcontrollers: Arduino Mega/Uno [2], ESP32 [8], NodeMCU/ESP8266 [9],     |
|       Raspberry Pi [1, 10]                                                        |
|     - Sensors: DHT11/22, BMP280, MQ2, MQ7, MQ135, DSM501A, SEN0189, Anemometers    |
|     - Specialized Platforms: 3D-Printed NanoSat Cube [5], IR Snow Sensors [4]     |
|                                                                                   |
|  2. TELEMETRY & NETWORK MESSAGING PROTOCOLS                                       |
|     - Protocols: MQTT & CloudMQTT [9], WebSockets [12], GSM / SMS [1, 2], Wi-Fi    |
|     - Ingestion Schemas: ISO 8601 JSON Data Stream Standardization [14]           |
|                                                                                   |
|  3. STORAGE & MULTI-TIER DATA MANAGEMENT                                          |
|     - Continuum Architecture: 3-Tier Edge-Fog-Cloud Continuum [10]                |
|     - Specialized Time-Series DB: Apache IoTDB (TsFile Columnar Storage) [13]     |
|     - NoSQL Document Stores: MongoDB vs Document-Based MySQL Benchmarks [15]      |
|                                                                                   |
|  4. ANALYTICS, REMOTE SENSING & APPLIED AI                                        |
|     - Machine Learning Models: KNN Snowfall Prediction [4], Adaptive Random      |
|       Forest (ARF) [10], Agglomerative Hierarchical Clustering (HAC) [10]         |
|     - Satellite Remote Sensing: Copernicus Sentinel-5P TROPOMI [11], NASA        |
|       MODIS/HAQAST Public Health Indicators [6]                                   |
|     - Empirical Climate Studies: Holocene Temperature & Solar Cycles [7],         |
|       Ecosystem Carbon Sequestration / DAC Tracking [3]                           |
+-----------------------------------------------------------------------------------+
```

---
*Generated by Gemini Notebook | Source Grounded Document*
