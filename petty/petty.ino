#include <WiFi.h>
#include <WebServer.h>
#include <ESP32Servo.h>

// ==========================================
// 1. ตั้งค่าเครือข่าย WiFi
// ==========================================
const char* ssid = "Eiei"; 
const char* password = "aaaaaaaa";
WebServer server(80);

// ==========================================
// 2. ตั้งค่าขา Pin ต่างๆ
// ==========================================
const int trigPin = 5;
const int echoPin = 18; 

const int in1Pin = 21;  
const int in2Pin = 19;
const int in3Pin = 22; 
const int in4Pin = 23;

Servo neckServo;
const int servoPin = 15;

// --- เพิ่มเซอร์โวไม้กวาด (Continuous Rotation) ---
Servo broomServo;            
const int broomServoPin = 17; // ต่อสายสัญญาณไม้กวาดเข้าขา 17

// ==========================================
// 3. ตัวแปรควบคุม และ ประกาศฟังก์ชันล่วงหน้า
// ==========================================
float smoothDistance = 0; 
const int safeDistance = 25; 

// ตัวแปรเก็บสถานะโหมดและรถ
bool isAutoMode = false; // เริ่มต้นให้เป็นโหมดบังคับมือ (Manual) ก่อน
String currentStatus = "หยุดนิ่ง";

// ประกาศฟังก์ชันล่วงหน้า (Function Prototypes)
void moveForward();
void moveBackward();
void turnLeft();
void turnRight();
void moveStop();
float getRawDistance();
void smartDelay(int ms);
void startBroom(); // ประกาศฟังก์ชันเปิดไม้กวาด
void stopBroom();  // ประกาศฟังก์ชันปิดไม้กวาด

// ==========================================
// ฟังก์ชันจัดการ Web Server
// ==========================================

// ส่งค่าระยะทางให้หน้าเว็บแบบ Real-time (AJAX)
void handleDistance() {
  server.send(200, "text/plain", String(smoothDistance, 2));
}

// หน้าเว็บหลัก
void handleRoot() {
  String html = "<!DOCTYPE html><html><head><meta charset=\"UTF-8\"><meta name=\"viewport\" content=\"width=device-width, initial-scale=1.0\">";
  html += "<title>Petty Robot</title>";
  html += "<style>body { font-family: sans-serif; text-align: center; margin-top: 20px; background-color: #1e1e24; color: white; }";
  html += ".btn{padding:15px;width:80%;max-width:300px;font-size:20px;border-radius:10px;border:none;margin:10px;cursor:pointer;font-weight:bold;box-shadow: 0 4px 6px rgba(0,0,0,0.3);} ";
  html += ".voice-btn{background-color:#007bff;color:white;} .auto-btn{background-color:#ff9800;color:white;} .stop-btn{background-color:#dc3545;color:white;} .ctrl-btn{background-color:#28a745;color:white;}";
  html += ".dist { font-size: 40px; color: #00e676; font-weight: bold; margin: 10px 0; }";
  html += "#result{margin-top:15px;font-size:18px;color:#ffeb3b;}</style></head><body>";
  
  html += "<h2>🤖 Petty Robot</h2>";
  html += "<h3>🧹 เพื่อนซี้สี่ขา (มาพร้อมไม้กวาด)</h3>";
  
  // แสดงระยะเซนเซอร์แบบ Real-time
  html += "<div>ระยะสิ่งกีดขวาง: <div class='dist'><span id='distValue'>--</span> cm</div></div>";
  
  // ปุ่มเปลี่ยนโหมด
  if(isAutoMode) {
    html += "<button class='btn auto-btn' onclick=\"fetch('/toggleAuto').then(()=>location.reload())\">โหมดปัจจุบัน: AUTO (กดเพื่อปิด)</button>";
  } else {
    html += "<button class='btn auto-btn' style='background-color:#6c757d;' onclick=\"fetch('/toggleAuto').then(()=>location.reload())\">โหมดปัจจุบัน: MANUAL (กดเพื่อเปิด Auto)</button>";
  }

  // ระบบสั่งงานด้วยเสียง
  html += "<hr style='border: 1px solid #444;'>";
  html += "<button class='btn voice-btn' onclick='startDictation()'>🎙️ กดพูดคำสั่งเสียง</button>";
  html += "<div id='result'>รอรับคำสั่ง... (เดินหน้า/ถอยหลัง/ซ้าย/ขวา/หยุด)</div>";
  html += "<div style='margin-top:15px;font-size:20px;color:#00bcd4;'>สถานะรถ: " + currentStatus + "</div>";
  
  // ปุ่มบังคับมือฉุกเฉิน
  html += "<hr style='border: 1px solid #444;'>";
  html += "<button class='btn ctrl-btn' onclick=\"fetch('/forward').then(()=>setTimeout(()=>location.reload(), 300))\">⬆️ เดินหน้า</button><br>";
  html += "<button class='btn ctrl-btn' style='width:38%;' onclick=\"fetch('/left').then(()=>setTimeout(()=>location.reload(), 300))\">⬅️ ซ้าย</button>";
  html += "<button class='btn ctrl-btn' style='width:38%;' onclick=\"fetch('/right').then(()=>setTimeout(()=>location.reload(), 300))\">ขวา ➡️</button><br>";
  html += "<button class='btn ctrl-btn' onclick=\"fetch('/backward').then(()=>setTimeout(()=>location.reload(), 300))\">⬇️ ถอยหลัง</button><br>";
  html += "<button class='btn stop-btn' onclick=\"fetch('/stop').then(()=>setTimeout(()=>location.reload(), 300))\">🛑 หยุดรถ</button>";

  // JavaScript สำหรับอัปเดตระยะทางและรับเสียง
  html += "<script>";
  html += "setInterval(function() { fetch('/dist').then(r => r.text()).then(t => document.getElementById('distValue').innerHTML = t); }, 500);";
  
  html += "function startDictation() { ";
  html += "  if (window.hasOwnProperty('webkitSpeechRecognition')) { ";
  html += "    var recognition = new webkitSpeechRecognition(); recognition.continuous = false; recognition.interimResults = false; recognition.lang = 'th-TH'; ";
  html += "    document.getElementById('result').innerHTML = 'กำลังฟัง... 👂'; recognition.start(); ";
  html += "    recognition.onresult = function(e) { ";
  html += "      var v = e.results[0][0].transcript.trim(); document.getElementById('result').innerHTML = 'คุณพูดว่า: \"' + v + '\"'; ";
  html += "      if(v.includes('เดินหน้า') || v.includes('ไปข้างหน้า')) { fetch('/forward').then(()=> setTimeout(()=>location.reload(), 800)); } ";
  html += "      else if(v.includes('ถอยหลัง') || v.includes('ถอย')) { fetch('/backward').then(()=> setTimeout(()=>location.reload(), 800)); } ";
  html += "      else if(v.includes('ซ้าย')) { fetch('/left').then(()=> setTimeout(()=>location.reload(), 800)); } ";
  html += "      else if(v.includes('ขวา')) { fetch('/right').then(()=> setTimeout(()=>location.reload(), 800)); } ";
  html += "      else if(v.includes('หยุด')) { fetch('/stop').then(()=> setTimeout(()=>location.reload(), 800)); } ";
  html += "      else { document.getElementById('result').innerHTML += '<br><span style=\"color:red\">❌ ไม่รู้จักคำสั่ง</span>'; }";
  html += "    }; recognition.onerror = function(e) { recognition.stop(); } ";
  html += "  } else { alert('เบราว์เซอร์ไม่รองรับไมค์'); } ";
  html += "}</script></body></html>";
  
  server.send(200, "text/html", html);
}

// ==========================================
// ฟังก์ชันควบคุมทิศทาง (Web API)
// ==========================================
void handleToggleAuto() { isAutoMode = !isAutoMode; moveStop(); server.send(200, "text/plain", "OK"); }
void handleForward()    { isAutoMode = false; currentStatus = "เดินหน้า (ไม้กวาดทำงาน)"; moveForward(); server.send(200, "text/plain", "OK"); }
void handleBackward()   { isAutoMode = false; currentStatus = "ถอยหลัง"; moveBackward(); server.send(200, "text/plain", "OK"); }
void handleLeft()       { isAutoMode = false; currentStatus = "เลี้ยวซ้าย"; turnLeft(); server.send(200, "text/plain", "OK"); }
void handleRight()      { isAutoMode = false; currentStatus = "เลี้ยวขวา"; turnRight(); server.send(200, "text/plain", "OK"); }
void handleStop()       { isAutoMode = false; currentStatus = "หยุดนิ่ง"; moveStop(); server.send(200, "text/plain", "OK"); }

// ==========================================
// ฟังก์ชัน Setup
// ==========================================
void setup() {
  Serial.begin(115200);

  pinMode(trigPin, OUTPUT); pinMode(echoPin, INPUT);
  pinMode(in1Pin, OUTPUT); pinMode(in2Pin, OUTPUT); pinMode(in3Pin, OUTPUT); pinMode(in4Pin, OUTPUT);

  ESP32PWM::allocateTimer(0); ESP32PWM::allocateTimer(1); ESP32PWM::allocateTimer(2); ESP32PWM::allocateTimer(3);
  
  // ตั้งค่าเซอร์โวคอ
  neckServo.setPeriodHertz(50);
  neckServo.attach(servoPin, 500, 2400);
  neckServo.write(90); 

  // ตั้งค่าเซอร์โวไม้กวาด (ขา 13)
  broomServo.setPeriodHertz(50);
  broomServo.attach(broomServoPin, 500, 2400);
  stopBroom(); // เริ่มต้นให้ไม้กวาดหยุดนิ่งก่อน
  
  moveStop();

  Serial.print("\nConnecting to Wi-Fi: "); Serial.println(ssid);
  WiFi.begin(ssid, password);
  while (WiFi.status() != WL_CONNECTED) { delay(500); Serial.print("."); }
  
  Serial.println("\nWiFi connected! IP Address: "); Serial.println(WiFi.localIP()); 
  
  server.on("/", handleRoot);
  server.on("/dist", handleDistance);
  server.on("/toggleAuto", handleToggleAuto);
  server.on("/forward", handleForward);
  server.on("/backward", handleBackward);
  server.on("/left", handleLeft);
  server.on("/right", handleRight);
  server.on("/stop", handleStop);
  
  server.begin();
  Serial.println("Web server started!");
}

// ==========================================
// ฟังก์ชัน Loop หลัก
// ==========================================
void loop() {
  server.handleClient(); 

  // อ่านเซนเซอร์ตลอดเวลาเพื่อโชว์บนหน้าเว็บ
  float currentDistance = getRawDistance();
  if (currentDistance > 0 && currentDistance < 400) {
    smoothDistance = (currentDistance * 0.3) + (smoothDistance * 0.7);
  }

  // --- ทำงานเฉพาะเมื่อเปิดโหมด AUTO เท่านั้น ---
  if (isAutoMode) {
    currentStatus = "สำรวจอัตโนมัติ (ไม้กวาดทำงาน)";
    if (smoothDistance > safeDistance) {
      moveForward(); // เดินหน้า -> ไม้กวาดจะหมุนอัตโนมัติ
    } else {
      moveStop(); // หยุดรถ -> ไม้กวาดจะหยุดอัตโนมัติ
      Serial.println("Obstacle Detected! Scanning...");
      smartDelay(500); 

      neckServo.write(0);
      smartDelay(700); 
      float rightDistance = getRawDistance();
      
      neckServo.write(180);
      smartDelay(700);
      float leftDistance = getRawDistance();

      neckServo.write(90);
      smartDelay(500);

      if (rightDistance > leftDistance && rightDistance > safeDistance) {
        turnRight(); smartDelay(800);
      } else if (leftDistance > rightDistance && leftDistance > safeDistance) {
        turnLeft(); smartDelay(800);
      } else {
        moveBackward(); smartDelay(1000);
        turnRight(); smartDelay(1000);
      }
      moveStop();
      smartDelay(200);
    }
  }
}

// ==========================================
// ฟังก์ชันช่วยเหลือต่างๆ (Helper Functions)
// ==========================================
float getRawDistance() {
  digitalWrite(trigPin, LOW); delayMicroseconds(2);
  digitalWrite(trigPin, HIGH); delayMicroseconds(10); digitalWrite(trigPin, LOW);
  long duration = pulseIn(echoPin, HIGH, 30000); 
  if (duration == 0) return 400; 
  return duration * 0.034 / 2;
}

void smartDelay(int ms) {
  unsigned long start = millis();
  while (millis() - start < ms) { server.handleClient(); delay(10); }
}

// ==========================================
// 🧹 ฟังก์ชันควบคุมเซอร์โวไม้กวาด
// ==========================================
void startBroom() {
  broomServo.write(180); // สั่งหมุนไม้กวาด
}

void stopBroom() {
  broomServo.write(90); // สั่งหยุดไม้กวาด (สำหรับ Continuous Rotation Servo 90 คือจุดหยุดนิ่ง)
}

// ==========================================
// 🚗 ฟังก์ชันควบคุมล้อ (ซิงค์กับไม้กวาด)
// ==========================================
void moveForward() { 
  startBroom(); // เดินหน้า -> ไม้กวาดปัดฝุ่น
  digitalWrite(in1Pin, LOW); digitalWrite(in2Pin, HIGH); digitalWrite(in3Pin, LOW); digitalWrite(in4Pin, HIGH); 
}

void moveBackward(){ 
  stopBroom(); // ถอยหลัง -> ปิดไม้กวาด
  digitalWrite(in1Pin, HIGH); digitalWrite(in2Pin, LOW); digitalWrite(in3Pin, HIGH); digitalWrite(in4Pin, LOW); 
}

void turnLeft() { 
  stopBroom(); // เลี้ยว -> ปิดไม้กวาด
  digitalWrite(in1Pin, HIGH); digitalWrite(in2Pin, LOW); digitalWrite(in3Pin, LOW); digitalWrite(in4Pin, HIGH); 
}

void turnRight() { 
  stopBroom(); // เลี้ยว -> ปิดไม้กวาด
  digitalWrite(in1Pin, LOW); digitalWrite(in2Pin, HIGH); digitalWrite(in3Pin, HIGH); digitalWrite(in4Pin, LOW); 
}

void moveStop() { 
  stopBroom(); // หยุดรถ -> ปิดไม้กวาด
  digitalWrite(in1Pin, LOW); digitalWrite(in2Pin, LOW); digitalWrite(in3Pin, LOW); digitalWrite(in4Pin, LOW); 
}