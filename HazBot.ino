#include <WiFi.h>
#include <WebServer.h>
#include <DHT.h>
#include <HTTPClient.h>

// ---------------- PINS ----------------
#define MQ135_PIN 34
#define MQ2_PIN   35
#define MQ7_PIN   32

#define DHTPIN 4
#define DHTTYPE DHT11

#define IN1 14
#define IN2 27
#define IN3 26
#define IN4 25

#define BUZZER 33
#define TRIG 5
#define ECHO 18

// Calibration: adjust until car turns ~90 degrees
// Place on floor, run, measure. Increase if < 90 deg, decrease if > 90 deg.
#define TURN_90_MS 550

// ---------------- WIFI ----------------
const char* ssid = "wifi-ssid";
const char* password = "password";

// ---------------- TELEGRAM ----------------
String botToken = "telegram-bot-token";
String chatID   = "telegram-chat-id";

WebServer server(80);
DHT dht(DHTPIN, DHTTYPE);

// ESP32-CAM IP — update this if it changes (LED server runs on port 82)
const char* camIP = "esp32-cam-ip";

bool alertSent = false;

// ---------------- MOTOR ----------------
bool manualOverride = true; // default: MANUAL
void forward(){ digitalWrite(IN1,HIGH); digitalWrite(IN2,LOW); digitalWrite(IN3,HIGH); digitalWrite(IN4,LOW); }
void backward(){ digitalWrite(IN1,LOW); digitalWrite(IN2,HIGH); digitalWrite(IN3,LOW); digitalWrite(IN4,HIGH); }
void left(){ digitalWrite(IN1,HIGH); digitalWrite(IN2,LOW); digitalWrite(IN3,LOW); digitalWrite(IN4,HIGH); }
void right(){ digitalWrite(IN1,LOW); digitalWrite(IN2,HIGH); digitalWrite(IN3,HIGH); digitalWrite(IN4,LOW); }
void stopCar(){ digitalWrite(IN1,LOW); digitalWrite(IN2,LOW); digitalWrite(IN3,LOW); digitalWrite(IN4,LOW); }

// ---------------- ULTRASONIC ----------------
long getDistance() {
  digitalWrite(TRIG, LOW); delayMicroseconds(2);
  digitalWrite(TRIG, HIGH); delayMicroseconds(10);
  digitalWrite(TRIG, LOW);
  long duration = pulseIn(ECHO, HIGH, 30000); // 30ms timeout prevents web server freezing
  if (duration == 0) return -1; // -1 means no echo received (out of range)
  return duration * 0.034 / 2;
}

// ---------------- TELEGRAM ----------------
void sendTelegram(String msg) {
  if (WiFi.status() != WL_CONNECTED) return;

  HTTPClient http;
  String url = "https://api.telegram.org/bot" + botToken +
               "/sendMessage?chat_id=" + chatID +
               "&text=" + msg;

  http.begin(url);
  int httpCode = http.GET();
  Serial.println("Telegram status: " + String(httpCode));
  http.end();
}

// ---------------- DATA ----------------
void handleData() {
  int mq135 = analogRead(MQ135_PIN);
  int mq2   = analogRead(MQ2_PIN);
  int mq7   = analogRead(MQ7_PIN);

  float temp = dht.readTemperature();
  float hum  = dht.readHumidity();
  long dist  = getDistance();

  if (mq135 > 3500 || mq2 > 3500 || mq7 > 850) {
    digitalWrite(BUZZER, HIGH);

    if (!alertSent) {
      sendTelegram("🚨 GAS DETECTED!");
      alertSent = true;
    }
  } else {
    digitalWrite(BUZZER, LOW);
    alertSent = false;
  }

  String data = String(mq135) + "," + String(mq2) + "," + String(mq7) + "," +
                String(temp) + "," + String(hum) + "," + String(dist);

  server.send(200, "text/plain", data);
}

// ---------------- WEBPAGE ----------------
void handleRoot() {

String html = R"rawliteral(
<!DOCTYPE html>
<html lang="en">
<head>
    <meta charset="UTF-8">
    <meta name="viewport" content="width=device-width, initial-scale=1.0, maximum-scale=1.0, user-scalable=no">
    <title>TERMINAL // Robot Dashboard</title>
    <link href="https://fonts.googleapis.com/css2?family=Orbitron:wght@400;700&family=Rajdhani:wght@500;700&display=swap" rel="stylesheet">
    <style>
        :root {
            --bg-color: #0b0f19;
            --panel-bg: rgba(16, 24, 43, 0.7);
            --primary-glow: #00f0ff;
            --secondary-glow: #f000ff;
            --warning-glow: #ff003c;
            --text-main: #e0e6ed;
            --text-muted: #8a9bb2;
        }

        body {
            margin: 0;
            padding: 20px;
            background-color: var(--bg-color);
            background-image: 
                linear-gradient(rgba(0, 240, 255, 0.05) 1px, transparent 1px),
                linear-gradient(90deg, rgba(0, 240, 255, 0.05) 1px, transparent 1px);
            background-size: 30px 30px;
            font-family: 'Rajdhani', sans-serif;
            color: var(--text-main);
            display: flex;
            flex-direction: column;
            align-items: center;
            overflow-x: hidden;
            -webkit-user-select: none;
            user-select: none;
        }

        h1 {
            font-family: 'Orbitron', sans-serif;
            font-size: 2rem;
            text-transform: uppercase;
            letter-spacing: 4px;
            color: #fff;
            text-shadow: 0 0 10px var(--primary-glow), 0 0 20px var(--primary-glow);
            margin-bottom: 30px;
            text-align: center;
        }

        .dashboard-grid {
            display: grid;
            grid-template-columns: repeat(auto-fit, minmax(300px, 1fr));
            gap: 20px;
            width: 100%;
            max-width: 1200px;
        }

        .panel {
            background: var(--panel-bg);
            border: 1px solid rgba(0, 240, 255, 0.2);
            border-radius: 12px;
            padding: 20px;
            box-shadow: 0 0 15px rgba(0, 0, 0, 0.5), inset 0 0 20px rgba(0, 240, 255, 0.05);
            backdrop-filter: blur(10px);
            position: relative;
            overflow: hidden;
        }

        .panel::before {
            content: '';
            position: absolute;
            top: 0;
            left: 0;
            width: 100%;
            height: 2px;
            background: linear-gradient(90deg, transparent, var(--primary-glow), transparent);
        }

        .panel-title {
            font-family: 'Orbitron', sans-serif;
            font-size: 1.2rem;
            color: var(--primary-glow);
            margin-bottom: 15px;
            border-bottom: 1px solid rgba(0, 240, 255, 0.2);
            padding-bottom: 10px;
            display: flex;
            align-items: center;
            gap: 10px;
        }

        /* Video Feed */
        .video-container {
            width: 100%;
            border-radius: 8px;
            overflow: hidden;
            border: 1px solid rgba(0, 240, 255, 0.3);
            box-shadow: 0 0 15px rgba(0, 240, 255, 0.1);
            position: relative;
            background: #000;
        }

        .video-container img {
            width: 100%;
            display: block;
        }

        .video-overlay {
            position: absolute;
            top: 10px;
            right: 10px;
            background: rgba(255, 0, 60, 0.2);
            color: var(--warning-glow);
            padding: 4px 8px;
            font-size: 0.8rem;
            font-family: 'Orbitron', sans-serif;
            border: 1px solid var(--warning-glow);
            border-radius: 4px;
            animation: pulse-warn 2s infinite;
        }

        @keyframes pulse-warn {
            0% { opacity: 0.8; }
            50% { opacity: 0.3; }
            100% { opacity: 0.8; }
        }

        /* Sensors Grid */
        .sensors-grid {
            display: grid;
            grid-template-columns: 1fr 1fr;
            gap: 15px;
        }

        .sensor-card {
            background: rgba(0, 0, 0, 0.4);
            border: 1px solid rgba(255, 255, 255, 0.1);
            border-radius: 8px;
            padding: 15px;
            text-align: center;
            transition: all 0.3s ease;
        }

        .sensor-card:hover {
            border-color: var(--primary-glow);
            transform: translateY(-2px);
            box-shadow: 0 5px 15px rgba(0, 240, 255, 0.1);
        }

        .sensor-label {
            font-size: 0.9rem;
            color: var(--text-muted);
            text-transform: uppercase;
            letter-spacing: 1px;
            margin-bottom: 5px;
        }

        .sensor-value {
            font-family: 'Orbitron', sans-serif;
            font-size: 1.8rem;
            color: #fff;
            text-shadow: 0 0 5px rgba(255, 255, 255, 0.5);
        }

        .sensor-value.alert {
            color: var(--warning-glow);
            text-shadow: 0 0 10px var(--warning-glow);
        }

        /* Controls */
        .controls-wrapper {
            display: flex;
            flex-direction: column;
            align-items: center;
            gap: 15px;
        }

        .d-pad {
            display: grid;
            grid-template-columns: repeat(3, 70px);
            grid-template-rows: repeat(3, 70px);
            gap: 10px;
            justify-content: center;
        }

        .btn {
            background: rgba(0, 240, 255, 0.1);
            border: 1px solid var(--primary-glow);
            color: var(--primary-glow);
            font-family: 'Orbitron', sans-serif;
            font-size: 1.2rem;
            border-radius: 8px;
            cursor: pointer;
            transition: all 0.1s ease;
            display: flex;
            align-items: center;
            justify-content: center;
            backdrop-filter: blur(5px);
            touch-action: manipulation;
        }

        .btn:active, .btn.active {
            background: var(--primary-glow);
            color: #000;
            box-shadow: 0 0 15px var(--primary-glow);
            transform: scale(0.95);
        }

        .btn-up { grid-column: 2; grid-row: 1; border-radius: 8px 8px 4px 4px; }
        .btn-left { grid-column: 1; grid-row: 2; border-radius: 8px 4px 4px 8px; }
        .btn-stop { grid-column: 2; grid-row: 2; border-color: var(--warning-glow); color: var(--warning-glow); }
        .btn-stop:active, .btn-stop.active { background: var(--warning-glow); box-shadow: 0 0 15px var(--warning-glow); color: #000; }
        .btn-right { grid-column: 3; grid-row: 2; border-radius: 4px 8px 8px 4px; }
        .btn-down { grid-column: 2; grid-row: 3; border-radius: 4px 4px 8px 8px; }

        /* LED Controls */
        .led-bar {
            display: flex;
            gap: 10px;
            margin-top: 14px;
        }
        .led-btn {
            flex: 1;
            padding: 10px;
            font-family: 'Orbitron', sans-serif;
            font-size: 0.8rem;
            border-radius: 6px;
            cursor: pointer;
            border: 1px solid rgba(255,255,255,0.15);
            background: rgba(0,0,0,0.4);
            color: var(--text-muted);
            transition: all 0.2s ease;
            letter-spacing: 1px;
        }
        .led-btn.on {
            border-color: #ffee00;
            color: #ffee00;
            background: rgba(255,238,0,0.12);
            box-shadow: 0 0 10px rgba(255,238,0,0.3);
        }
        .led-btn.off {
            border-color: #555;
            color: #555;
            background: rgba(0,0,0,0.3);
        }

        /* Mode Toggle */
        .mode-toggle-wrapper {
            display: flex; align-items: center; justify-content: center;
            gap: 14px; margin-bottom: 18px;
        }
        .mode-label {
            font-family: 'Orbitron', sans-serif; font-size: 0.7rem;
            letter-spacing: 2px; transition: color 0.3s, text-shadow 0.3s;
        }
        .mode-label.active   { color: var(--primary-glow); text-shadow: 0 0 8px var(--primary-glow); }
        .mode-label.inactive { color: #333; }
        .toggle-switch { position: relative; width: 54px; height: 28px; cursor: pointer; }
        .toggle-switch input { opacity: 0; width: 0; height: 0; position: absolute; }
        .toggle-track {
            position: absolute; inset: 0;
            background: rgba(0,240,255,0.08);
            border: 1px solid rgba(0,240,255,0.4);
            border-radius: 28px; transition: 0.3s;
        }
        .toggle-track::before {
            content: ''; position: absolute;
            width: 20px; height: 20px; left: 4px; top: 3px;
            background: var(--primary-glow); border-radius: 50%;
            transition: transform 0.3s; box-shadow: 0 0 8px var(--primary-glow);
        }
        .toggle-switch input:checked ~ .toggle-track { background: rgba(240,0,255,0.08); border-color: var(--secondary-glow); }
        .toggle-switch input:checked ~ .toggle-track::before { transform: translateX(26px); background: var(--secondary-glow); box-shadow: 0 0 8px var(--secondary-glow); }

        @media (max-width: 768px) {
            .dashboard-grid { grid-template-columns: 1fr; }
            h1 { font-size: 1.5rem; }
        }
    </style>
</head>
<body>

    <h1>SYSTEM STATUS // HAZ-BOT</h1>

    <div class="dashboard-grid">
        
        <!-- Video Feed Panel -->
        <div class="panel">
            <div class="panel-title">LIVE_FEED.SYS</div>
            <div class="video-container">
                <!-- Using the ESP32-CAM IP -->
                <img src="http://[IP_ADDRESS]/stream" alt="Live Stream" onerror="this.src='data:image/svg+xml;utf8,<svg xmlns=\'http://www.w3.org/2000/svg\' width=\'320\' height=\'240\'><rect width=\'100%\' height=\'100%\' fill=\'%230b0f19\'/><text x=\'50%\' y=\'50%\' fill=\'%2300f0ff\' font-family=\'Orbitron\' font-size=\'14\' text-anchor=\'middle\'>CAMERA_OFFLINE</text></svg>'">
                <div class="video-overlay">REC</div>
            </div>
            <!-- ESP32-CAM LED Control -->
            <div class="led-bar">
                <button id="led-on-btn"  class="led-btn" onpointerdown="camLed(true)">&#9788; LED ON</button>
                <button id="led-off-btn" class="led-btn off" onpointerdown="camLed(false)">&#9789; LED OFF</button>
            </div>
        </div>

        <!-- Sensors Panel -->
        <div class="panel">
            <div class="panel-title">TELEMETRY_DATA.DAT</div>
            <div class="sensors-grid">
                <div class="sensor-card">
                    <div class="sensor-label">MQ135 (Air Qual)</div>
                    <div class="sensor-value" id="mq135">---</div>
                </div>
                <div class="sensor-card">
                    <div class="sensor-label">MQ2 (Smoke/Gas)</div>
                    <div class="sensor-value" id="mq2">---</div>
                </div>
                <div class="sensor-card">
                    <div class="sensor-label">MQ7 (CO)</div>
                    <div class="sensor-value" id="mq7">---</div>
                </div>
                <div class="sensor-card">
                    <div class="sensor-label">Temperature</div>
                    <div class="sensor-value"><span id="temp">--</span>°C</div>
                </div>
                <div class="sensor-card" style="grid-column: 1 / -1;">
                    <div class="sensor-label">Relative Humidity</div>
                    <div class="sensor-value"><span id="hum">--</span>%</div>
                </div>
                <div class="sensor-card" style="grid-column: 1 / -1;" id="dist-card">
                    <div class="sensor-label">Ultrasonic Distance</div>
                    <div class="sensor-value" id="dist-text">-- cm</div>
                </div>
            </div>
        </div>

        <!-- Controls Panel -->
        <div class="panel">
            <div class="panel-title" id="ctrl-panel-title">MANUAL_OVERRIDE.EXE</div>
            <div class="controls-wrapper">

                <!-- Mode Toggle -->
                <div class="mode-toggle-wrapper">
                    <span class="mode-label active" id="lbl-manual">MANUAL</span>
                    <label class="toggle-switch">
                        <input type="checkbox" id="mode-toggle" onchange="setMode(this.checked)">
                        <div class="toggle-track"></div>
                    </label>
                    <span class="mode-label inactive" id="lbl-auto">AUTO</span>
                </div>

                <div class="d-pad" id="dpad-grid">
                    <div class="btn btn-up" id="btn-fw">W</div>
                    <div class="btn btn-left" id="btn-lt">A</div>
                    <div class="btn btn-stop" id="btn-st">STP</div>
                    <div class="btn btn-right" id="btn-rt">D</div>
                    <div class="btn btn-down" id="btn-bk">S</div>
                </div>
                <p style="color: var(--text-muted); font-size: 0.9rem; text-align: center; margin-top: 15px;" id="ctrl-hint">
                    WASD / ARROW KEYS OR HUD BUTTONS
                </p>
            </div>
        </div>


    </div>

    <script>
        // Data Fetching
        function updateData(){
            fetch('/data').then(r=>r.text()).then(d=>{
                let v = d.split(',');
                
                const mq135Val = parseInt(v[0]);
                const mq135El = document.getElementById("mq135");

                mq135El.innerHTML = v[0];
                document.getElementById("mq2").innerHTML = v[1];
                document.getElementById("mq7").innerHTML = v[2];
                document.getElementById("temp").innerHTML = v[3];
                document.getElementById("hum").innerHTML = v[4];

                // Distance update
                if(v.length > 5) {
                    const d = parseInt(v[5]);
                    const distEl = document.getElementById("dist-text");
                    const distCard = document.getElementById("dist-card");
                    if(d === -1) {
                        distEl.innerText = 'OUT OF RANGE';
                        distCard.style.borderColor = 'rgba(255,255,255,0.1)';
                    } else {
                        distEl.innerText = d + ' cm';
                        // Color-code the card by proximity
                        if(d < 10) distCard.style.borderColor = 'var(--warning-glow)';
                        else if(d < 50) distCard.style.borderColor = 'orange';
                        else distCard.style.borderColor = 'rgba(0,255,0,0.5)';
                    }
                }

                // Cyberpunk Alert Effect
                if(mq135Val > 3500) {
                    mq135El.classList.add('alert');
                } else {
                    mq135El.classList.remove('alert');
                }
            }).catch(e => console.log('Conn Err'));
        }

        setInterval(updateData, 500);

        // --- ESP32-CAM LED CONTROL (direct) ---
        const CAM_IP = 'http://[IP_ADDRESS]';
        function camLed(on) {
            fetch(on ? CAM_IP + '/ledon' : CAM_IP + '/ledoff').catch(e => console.log('LED err:', e));
            document.getElementById('led-on-btn').className  = 'led-btn ' + (on  ? 'on'  : '');
            document.getElementById('led-off-btn').className = 'led-btn ' + (!on ? 'off' : '');
        }

        // --- MODE CONTROL ---
        let autoMode = false;
        function setMode(isAuto) {
            autoMode = isAuto;
            fetch(isAuto ? '/auto' : '/manual').catch(e => console.log('Mode err:', e));
            document.getElementById('lbl-manual').className   = 'mode-label ' + (!isAuto ? 'active' : 'inactive');
            document.getElementById('lbl-auto').className     = 'mode-label ' + (isAuto  ? 'active' : 'inactive');
            const dpad = document.getElementById('dpad-grid');
            dpad.style.opacity       = isAuto ? '0.3' : '1';
            dpad.style.pointerEvents = isAuto ? 'none' : 'auto';
            document.getElementById('ctrl-panel-title').textContent = isAuto ? 'AUTONOMOUS_MODE.EXE' : 'MANUAL_OVERRIDE.EXE';
            document.getElementById('ctrl-hint').textContent = isAuto
                ? 'ROBOT IS NAVIGATING AUTONOMOUSLY'
                : 'WASD / ARROW KEYS OR HUD BUTTONS';
            if (isAuto) { fetch('/stop').catch(()=>{}); }
        }

        // --- CONTROLS LOGIC ---
        let currentCmd = '';
        
        function sendCmd(cmd) {
            if (currentCmd !== cmd) {
                fetch(cmd).catch(e=>console.log(e));
                currentCmd = cmd;
            }
        }

        function releaseCmd() {
            sendCmd('/stop');
        }

        // D-PAD Button Bindings (Mouse & Touch)
        const bindBtn = (id, cmd) => {
            const el = document.getElementById(id);
            if(!el) return;
            
            const press = (e) => { e.preventDefault(); el.classList.add('active'); sendCmd(cmd); };
            const release = (e) => { e.preventDefault(); el.classList.remove('active'); releaseCmd(); };
            
            el.addEventListener('mousedown', press);
            el.addEventListener('touchstart', press, {passive: false});
            
            el.addEventListener('mouseup', release);
            el.addEventListener('mouseleave', release);
            el.addEventListener('touchend', release);
        };

        bindBtn('btn-fw', '/forward');
        bindBtn('btn-bk', '/backward');
        bindBtn('btn-lt', '/left');
        bindBtn('btn-rt', '/right');

        // Stop button is special (stick)
        const btnSt = document.getElementById('btn-st');
        const pressSt = (e) => { e.preventDefault(); btnSt.classList.add('active'); fetch('/stop'); currentCmd = '/stop'; setTimeout(()=>btnSt.classList.remove('active'), 200); };
        btnSt.addEventListener('mousedown', pressSt);
        btnSt.addEventListener('touchstart', pressSt, {passive: false});

        // --- KEYBOARD CONTROLS (Arrow Keys + WASD) ---
        const keyMap = {
            'ArrowUp':    { cmd: '/forward',  btnId: 'btn-fw' },
            'ArrowDown':  { cmd: '/backward', btnId: 'btn-bk' },
            'ArrowLeft':  { cmd: '/left',     btnId: 'btn-lt' },
            'ArrowRight': { cmd: '/right',    btnId: 'btn-rt' },
            'w': { cmd: '/forward',  btnId: 'btn-fw' },
            's': { cmd: '/backward', btnId: 'btn-bk' },
            'a': { cmd: '/left',     btnId: 'btn-lt' },
            'd': { cmd: '/right',    btnId: 'btn-rt' },
        };
        let activeKey = null;

        document.addEventListener('keydown', function(e) {
            if (autoMode) return;
            const mapping = keyMap[e.key];
            if (!mapping || activeKey === e.key) return;
            e.preventDefault();
            activeKey = e.key;
            sendCmd(mapping.cmd);
            // Highlight corresponding D-pad button
            const btn = document.getElementById(mapping.btnId);
            if(btn) btn.classList.add('active');
        });

        document.addEventListener('keyup', function(e) {
            const mapping = keyMap[e.key];
            if (!mapping) return;
            e.preventDefault();
            activeKey = null;
            releaseCmd();
            // Un-highlight D-pad button
            const btn = document.getElementById(mapping.btnId);
            if(btn) btn.classList.remove('active');
        });

    </script>
</body>
</html>
)rawliteral";

  html.replace("[IP_ADDRESS]", camIP);
  server.send(200, "text/html", html);
}

// ---------------- ROUTES ----------------
void setupRoutes() {
  server.on("/", handleRoot);
  server.on("/data", handleData);

  server.on("/forward",  [](){ manualOverride = true;  forward();  server.send(200,"text/plain","OK"); });
  server.on("/backward", [](){ manualOverride = true;  backward(); server.send(200,"text/plain","OK"); });
  server.on("/left",     [](){ manualOverride = true;  left();     server.send(200,"text/plain","OK"); });
  server.on("/right",    [](){ manualOverride = true;  right();    server.send(200,"text/plain","OK"); });
  server.on("/stop",     [](){ stopCar(); server.send(200,"text/plain","OK"); });
  server.on("/auto",     [](){ manualOverride = false; stopCar(); server.send(200,"text/plain","AUTO"); });
  server.on("/manual",   [](){ manualOverride = true;  server.send(200,"text/plain","MANUAL"); });

}

// ---------------- SETUP ----------------
void setup() {
  Serial.begin(115200);

  pinMode(IN1,OUTPUT);
  pinMode(IN2,OUTPUT);
  pinMode(IN3,OUTPUT);
  pinMode(IN4,OUTPUT);
  pinMode(BUZZER, OUTPUT);

  pinMode(TRIG, OUTPUT);
  pinMode(ECHO, INPUT);

  stopCar();
  dht.begin();

  WiFi.begin(ssid, password);
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }

  Serial.println("\nConnected!");
  Serial.println(WiFi.localIP());

  setupRoutes();
  server.begin();
}

// ---------------- LOOP ----------------
void loop() {

  server.handleClient();

  // AUTONOMOUS MODE
  long dist = getDistance();

  if (!manualOverride) {
    if (dist > 0 && dist < 20) {
      // Obstacle detected — stop, turn exactly 90 degrees, resume
      stopCar();
      delay(300);
      right();
      delay(TURN_90_MS);
      forward();
    } else {
      forward(); // Clear path (or out of range) — keep driving forward
    }
  }
}