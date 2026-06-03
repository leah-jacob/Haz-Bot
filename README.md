# 🤖 HazBot // Smart Gas-Detecting Robot Car

HazBot is an ESP32-powered hazard detection and exploration robot. It is designed to navigate hazardous environments, monitor air quality (detecting toxic gases and smoke), track environmental metrics (temperature and humidity), and stream real-time video via a co-mounted ESP32-CAM module. 

The robot features a futuristic, cyberpunk-themed web control dashboard that allows for real-time telemetry updates, manual remote control over WiFi, and toggling an autonomous obstacle-avoidance navigation mode. When toxic gas levels exceed safety thresholds, the robot activates an onboard buzzer and immediately broadcasts an emergency alert to a configured Telegram group/chat.

---

## ⚡ Features
- **Hazard Monitoring:** Triple gas sensor array (`MQ135` for air quality, `MQ2` for combustible gas/smoke, and `MQ7` for Carbon Monoxide).
- **Environmental Telemetry:** Real-time temperature & humidity logging via a `DHT11` sensor.
- **Autonomous Navigation:** Ultrasonic obstacle avoidance (using `HC-SR04` sensor) that halts the car, turns 90 degrees, and resumes forward motion when an obstacle is within 20cm.
- **Dual Control Modes:** Switch dynamically between autonomous and manual control (WASD/Arrow keys or D-pad via the web HUD).
- **Emergency Broadcasts:** Automated Telegram bot notifications sent upon gas leakage detection.
- **Live Video Streaming & Flash Control:** Real-time MJPEG camera stream and flash LED control via a co-mounted ESP32-CAM.

---

## 🔌 Hardware Pin Mapping

Connect the components to your ESP32 board according to the following layout:

| Component | Pin Type | ESP32 Pin | Description |
| :--- | :--- | :--- | :--- |
| **L298N Motor Driver** | IN1 | GPIO 14 | Left Motor Forward |
| | IN2 | GPIO 27 | Left Motor Backward |
| | IN3 | GPIO 26 | Right Motor Forward |
| | IN4 | GPIO 25 | Right Motor Backward |
| **MQ-135 Sensor** | Analog Out | GPIO 34 | Air Quality Index |
| **MQ-2 Sensor** | Analog Out | GPIO 35 | Smoke / LPG / Propane |
| **MQ-7 Sensor** | Analog Out | GPIO 32 | Carbon Monoxide (CO) |
| **DHT11 Sensor** | Data Out | GPIO 4 | Temperature & Humidity |
| **HC-SR04 Sensor** | Trigger | GPIO 5 | Ultrasonic Transmitter |
| | Echo | GPIO 18 | Ultrasonic Receiver |
| **Buzzer** | Positive | GPIO 33 | Alarm Indicator |

> [!NOTE]
> Ensure that all ground (GND) pins from the motor driver, sensor modules, and power source are connected to the ESP32 GND pin to form a common ground.

---

## ⚙️ Software Installation & Setup

Follow these steps to compile and flash the firmware for both the **ESP32 Main Board** and the **ESP32-CAM Module**.

### 1. Arduino IDE Setup (For Both Boards)
1. Download and install the [Arduino IDE](https://www.arduino.cc/en/software).
2. Go to **File > Preferences**.
3. In **Additional Boards Manager URLs**, paste the following Espressif boards package URL:
   ```text
   https://raw.githubusercontent.com/espressif/arduino-esp32/gh-pages/package_esp32_dev_index.json
   ```
4. Go to **Tools > Board > Boards Manager...**, search for `esp32` (by Espressif Systems), and install the package.

### 2. Main ESP32 Libraries
Open the **Library Manager** (**Sketch > Include Library > Manage Libraries...**) and install:
- **DHT Sensor Library** by *Adafruit*
- **Adafruit Unified Sensor** (required dependency for DHT library)

---

## 📸 ESP32-CAM Configuration

The ESP32-CAM requires a separate sketch to serve the live MJPEG camera feed and handle commands to turn its built-in high-power flash LED on/off.

### ESP32-CAM Wiring for Programming
Since most ESP32-CAM boards lack an onboard USB-to-UART converter, you must use an **FTDI Programmer** (or an ESP32-CAM-MB programming shield) connected as follows:

| FTDI Programmer | ESP32-CAM Pin |
| :--- | :--- |
| **VCC (Set to 5V)** | 5V / VCC |
| **GND** | GND |
| **TX** | U0R (RX) |
| **RX** | U0T (TX) |
| **GND** | GPIO 0 *(Bridge to GND only while flashing)* |

> [!IMPORTANT]
> You must connect **GPIO 0 to GND** before powering on/resetting the ESP32-CAM to put it in bootloader mode. Remove this connection once programming is complete.

### ESP32-CAM Firmware
Create a new sketch in Arduino IDE, paste the following code, update the WiFi credentials, and flash it to the ESP32-CAM (Select Board: **AI Thinker ESP32-CAM**):

```cpp
#include "esp_camera.h"
#include <WiFi.h>
#include "esp_http_server.h"

// AI-Thinker Camera Pins
#define PWDN_GPIO_NUM     32
#define RESET_GPIO_NUM    -1
#define XCLK_GPIO_NUM      0
#define SIOD_GPIO_NUM     26
#define SIOC_GPIO_NUM     27
#define Y9_GPIO_NUM       35
#define Y8_GPIO_NUM       34
#define Y7_GPIO_NUM       39
#define Y6_GPIO_NUM       36
#define Y5_GPIO_NUM       21
#define Y4_GPIO_NUM       19
#define Y3_GPIO_NUM       18
#define Y2_GPIO_NUM        5
#define VSYNC_GPIO_NUM    25
#define HREF_GPIO_NUM     23
#define PCLK_GPIO_NUM     22

// Onboard Flash LED
#define FLASH_GPIO_NUM     4

const char* ssid = "YOUR_WIFI_SSID";
const char* password = "YOUR_WIFI_PASSWORD";

httpd_handle_t stream_httpd = NULL;

static esp_err_t stream_handler(httpd_req_t *req) {
  camera_fb_t * fb = NULL;
  esp_err_t res = ESP_OK;
  size_t _jpg_buf_len = 0;
  uint8_t * _jpg_buf = NULL;
  char * part_buf[64];

  res = httpd_resp_set_type(req, "multipart/x-mixed-replace;boundary=123456789000000000000987654321");
  if(res != ESP_OK) return res;

  while(true) {
    fb = esp_camera_fb_get();
    if (!fb) {
      Serial.println("Camera capture failed");
      res = ESP_FAIL;
    } else {
      if(fb->format != PIXFORMAT_JPEG) {
        bool jpeg_converted = frame2jpg(fb, 80, &_jpg_buf, &_jpg_buf_len);
        esp_camera_fb_return(fb);
        fb = NULL;
        if(!jpeg_converted) {
          Serial.println("JPEG compression failed");
          res = ESP_FAIL;
        }
      } else {
        _jpg_buf_len = fb->len;
        _jpg_buf = fb->buf;
      }
    }
    if(res == ESP_OK) {
      size_t hlen = snprintf((char *)part_buf, 64, "Content-Type: image/jpeg\r\nContent-Length: %u\r\n\r\n", _jpg_buf_len);
      res = httpd_resp_send_chunk(req, (const char *)part_buf, hlen);
    }
    if(res == ESP_OK) {
      res = httpd_resp_send_chunk(req, (const char *)_jpg_buf, _jpg_buf_len);
    }
    if(res == ESP_OK) {
      res = httpd_resp_send_chunk(req, "\r\n--123456789000000000000987654321\r\n", 37);
    }
    if(fb) {
      esp_camera_fb_return(fb);
      fb = NULL;
      _jpg_buf = NULL;
    } else if(_jpg_buf) {
      free(_jpg_buf);
      _jpg_buf = NULL;
    }
    if(res != ESP_OK) break;
  }
  return res;
}

static esp_err_t ledon_handler(httpd_req_t *req) {
  digitalWrite(FLASH_GPIO_NUM, HIGH);
  httpd_resp_set_hdr(req, "Access-Control-Allow-Origin", "*");
  httpd_resp_send(req, "LED ON", 6);
  return ESP_OK;
}

static esp_err_t ledoff_handler(httpd_req_t *req) {
  digitalWrite(FLASH_GPIO_NUM, LOW);
  httpd_resp_set_hdr(req, "Access-Control-Allow-Origin", "*");
  httpd_resp_send(req, "LED OFF", 7);
  return ESP_OK;
}

void startCameraServer() {
  httpd_config_t config = HTTPD_DEFAULT_CONFIG();
  config.server_port = 80;

  httpd_uri_t stream_uri = { .uri = "/stream", .method = HTTP_GET, .handler = stream_handler, .user_ctx = NULL };
  httpd_uri_t ledon_uri = { .uri = "/ledon", .method = HTTP_GET, .handler = ledon_handler, .user_ctx = NULL };
  httpd_uri_t ledoff_uri = { .uri = "/ledoff", .method = HTTP_GET, .handler = ledoff_handler, .user_ctx = NULL };
  
  if (httpd_start(&stream_httpd, &config) == ESP_OK) {
    httpd_register_uri_handler(stream_httpd, &stream_uri);
    httpd_register_uri_handler(stream_httpd, &ledon_uri);
    httpd_register_uri_handler(stream_httpd, &ledoff_uri);
  }
}

void setup() {
  Serial.begin(115200);
  pinMode(FLASH_GPIO_NUM, OUTPUT);
  digitalWrite(FLASH_GPIO_NUM, LOW);

  camera_config_t config;
  config.ledc_channel = LEDC_CHANNEL_0;
  config.ledc_timer = LEDC_TIMER_0;
  config.pin_d0 = Y2_GPIO_NUM;
  config.pin_d1 = Y3_GPIO_NUM;
  config.pin_d2 = Y4_GPIO_NUM;
  config.pin_d3 = Y5_GPIO_NUM;
  config.pin_d4 = Y6_GPIO_NUM;
  config.pin_d5 = Y7_GPIO_NUM;
  config.pin_d6 = Y8_GPIO_NUM;
  config.pin_d7 = Y9_GPIO_NUM;
  config.pin_xclk = XCLK_GPIO_NUM;
  config.pin_sscb_sda = SIOD_GPIO_NUM;
  config.pin_sscb_scl = SIOC_GPIO_NUM;
  config.pin_vsync = VSYNC_GPIO_NUM;
  config.pin_href = HREF_GPIO_NUM;
  config.pin_pclk = PCLK_GPIO_NUM;
  config.pin_pwdn = PWDN_GPIO_NUM;
  config.pin_reset = RESET_GPIO_NUM;
  config.xclk_freq_hz = 20000000;
  config.pixel_format = PIXFORMAT_JPEG;
  
  if(psramFound()) {
    config.frame_size = FRAMESIZE_VGA;
    config.jpeg_quality = 12;
    config.fb_count = 2;
  } else {
    config.frame_size = FRAMESIZE_CIF;
    config.jpeg_quality = 12;
    config.fb_count = 1;
  }

  esp_err_t err = esp_camera_init(&config);
  if (err != ESP_OK) {
    Serial.printf("Camera init failed: 0x%x", err);
    return;
  }

  sensor_t * s = esp_camera_sensor_get();
  s->set_framesize(s, FRAMESIZE_QVGA); // Downsample to 320x240 for high-framerate streaming

  WiFi.begin(ssid, password);
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println("\nWiFi Connected!");
  Serial.print("Camera Stream URL: http://");
  Serial.println(WiFi.localIP());

  startCameraServer();
}

void loop() {
  delay(10);
}
```

Write down the IP address shown in the Serial Monitor once connected. This is the **ESP32-CAM IP**.

---

## 💬 Telegram Bot Configuration

HazBot uses Telegram's HTTP API to alert you immediately of toxic leaks. Follow these steps to set up your bot and retrieve your **Token** and **Chat ID**:

### 1. Create a Bot and Get the Token
1. Open Telegram and search for the official **@BotFather** bot.
2. Click **Start** (or send `/start`).
3. Send the command:
   ```text
   /newbot
   ```
4. Follow the prompts:
   - Provide a display name for your bot (e.g., `HazBot Alert System`).
   - Give it a unique username that must end in `bot` (e.g., `hazard_detection_car_bot`).
5. **Copy the HTTP API Token** provided by BotFather. It looks like:
   `123456789:ABCdefGhIJKlmNoPQRsTUVwxyZ`
   This is your `botToken`.

### 2. Get Your Chat ID
To send you messages, the bot needs your personal Chat ID (or a Group Chat ID).
1. Click the link to your newly created bot in the BotFather chat and press **Start** to open a chat channel.
2. Send a dummy message to the bot (e.g., `hello`).
3. To retrieve your Chat ID:
   - **Method A (Quick):** Search for **@userinfobot** or **@GetIDBot** in Telegram, press **Start**, and it will reply with your numerical Chat ID (e.g., `987654321`).
   - **Method B (Official API):** Open your web browser and go to the following URL (replace `<YOUR_BOT_TOKEN>` with the token from Step 1):
     ```text
     https://api.telegram.org/bot<YOUR_BOT_TOKEN>/getUpdates
     ```
     Look closely at the JSON response. Under `"message" -> "chat"`, you will find your account's `"id"` number:
     ```json
     "chat":{"id":987654321,"first_name":"John","type":"private"}
     ```
     Copy this number. This is your `chatID`.

---

## 🚀 Configuring & Flashing HazBot Firmware

Open [HazBot.ino](file:///d:/Projects/HazBot/HazBot.ino) in your Arduino IDE and update the following configuration sections:

### 1. Networking & Telegram Setup
Replace the placeholders at lines 28–39 with your configurations:
```cpp
// ---------------- WIFI ----------------
const char* ssid = "YOUR_WIFI_SSID";             // Your local WiFi network SSID
const char* password = "YOUR_WIFI_PASSWORD";     // Your local WiFi password

// ---------------- TELEGRAM ----------------
String botToken = "123456789:ABCdefGhIJKlmNoPQRsTUVwxyZ"; // From BotFather
String chatID   = "987654321";                             // From userinfobot or getUpdates

// ESP32-CAM IP — update this if it changes
const char* camIP = "192.168.1.XX";                       // The IP address of your ESP32-CAM
```

### 2. Camera Integration Fix
The HTML file served by HazBot contains a placeholder `[IP_ADDRESS]` for the ESP32-CAM stream. You can dynamically insert your `camIP` configuration variable into the page content by modifying the `handleRoot()` function in [HazBot.ino](file:///d:/Projects/HazBot/HazBot.ino#L105-L619).

Update `handleRoot()` to substitute the IP dynamically:

```cpp
void handleRoot() {
  String html = R"rawliteral(
  ...
  )rawliteral";
  
  // Dynamically inject the camera IP address into the HTML layout
  html.replace("[IP_ADDRESS]", camIP);
  
  server.send(200, "text/html", html);
}
```

### 3. Uploading Code to Main ESP32
1. Disconnect the ESP32-CAM and connect your main ESP32 board to your computer via USB.
2. Select your board under **Tools > Board** (usually **ESP32 Dev Module**).
3. Select the correct COM port under **Tools > Port**.
4. Press **Upload**.
5. Once uploaded, open the **Serial Monitor** at **115200 baud**, hit the EN/RST button on the board, and copy the IP address printed on connection.

---

## 🎮 How to Control HazBot

1. Open a browser on a device connected to the same WiFi network.
2. Navigate to the main ESP32's IP address (e.g. `http://192.168.1.150`).
3. You will be greeted by the **Cyberpunk Robot Dashboard**.

### Operational Modes

#### ⌨️ Manual Override Mode
- **Controls:** Use the virtual HUD D-Pad buttons, press the standard **WASD** keys, or use the **Arrow Keys** on your keyboard.
- **Fail-safe:** Releasing a button or key automatically halts the robot (sends `/stop`) to prevent collisions.
- **Video:** The HUD displays a real-time live feed. Toggle the ESP32-CAM's onboard Flash LED via the dashboard's **LED ON / LED OFF** buttons to explore pitch-dark areas.

#### 🤖 Autonomous Navigation Mode
- Toggle the slider on the dashboard to **AUTO**.
- The robot navigates independently, driving forward.
- If the ultrasonic sensor detects an obstacle within 20cm, the robot will stop, turn 90° to the right (calibrated by `TURN_90_MS`), and continue moving forward.

#### 🚨 Alarm Thresholds
If environmental gas concentrations exceed the safety limits:
- **MQ135** (Air Quality Index) > `3500`
- **MQ2** (Combustible Gas/Smoke) > `3500`
- **MQ7** (Carbon Monoxide) > `850`

The onboard buzzer will beep loudly, and a telegram message (**"🚨 GAS DETECTED!"**) will instantly be delivered to your device.

---

## 👥 Authors & Contributors

This project was developed by:
- **Adidev Manoj**
- **Binil K Joseph**
- **Leah Ann Jacob**
- **Milindh Soman**
