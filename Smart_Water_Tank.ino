#define BLYNK_TEMPLATE_ID "TMPL34Yg8_wrT"
#define BLYNK_TEMPLATE_NAME "Smart Water Tank"
#define BLYNK_AUTH_TOKEN "eO755vLveAL14csq58cka7ZjnR_wfIoS"

#include <ESP8266WiFi.h>
#include <BlynkSimpleEsp8266.h>

char auth[] = "eO755vLveAL14csq58cka7ZjnR_wfIoS";
char ssid[] = "PIYUSH-VICTUS";
char pass[] = "qwerty06";


// ---------- Pins ----------
#define TRIG D5
#define ECHO D6
#define RELAY D1   // Active LOW motor relay

// ---------- Variables ----------
int waterLevel = 0;
long duration;
int distance;
bool motorState = false;
bool sensorActive = true;
bool manualMode = false;           // Manual mode flag
unsigned long delayStartTime = 0;
unsigned long lastReadTime = 0;

// ---------- Configuration ----------
const int TANK_HEIGHT = 16;           // Measured tank height in cm
const int MOTOR_ON_THRESHOLD = 70;    // Motor turns ON at 70%
const int MOTOR_OFF_THRESHOLD = 80;   // Motor turns OFF at 80%
const unsigned long PAUSE_TIME = 20000;     // 20 seconds pause after tank full
const unsigned long READ_INTERVAL = 1000;   // Read sensor every 1 second

// ---------- Blynk Virtual Pins ----------
#define VPIN_LEVEL V0          // Water level display
#define VPIN_MOTOR V1          // Motor state display
#define VPIN_MODE V2           // Auto/Manual mode switch
#define VPIN_MANUAL_BUTTON V3  // Manual motor control button

// ========================================
// BLYNK HANDLERS
// ========================================

// ========== Auto/Manual Mode Switch (V2) ==========
BLYNK_WRITE(VPIN_MODE) {
  int modeValue = param.asInt();
  manualMode = (modeValue == 1);  // 1 = Manual, 0 = Auto

  if (manualMode) {
    // Entering Manual Mode
    digitalWrite(RELAY, HIGH);  // Turn motor OFF for safety
    motorState = false;
    Blynk.virtualWrite(VPIN_MOTOR, 0);
    Serial.println("🔧 Manual Mode Enabled — Use V3 button to control motor");
  } else {
    // Returning to Auto Mode
    digitalWrite(RELAY, HIGH);  // Turn motor OFF
    motorState = false;
    sensorActive = true;  // Resume sensor
    Blynk.virtualWrite(VPIN_MOTOR, 0);
    Blynk.virtualWrite(VPIN_MANUAL_BUTTON, 0);  // Reset manual button
    Serial.println("🤖 Auto Mode Enabled — System controls motor automatically");
  }
}

// ========== Manual Motor Control Button (V3) ==========
BLYNK_WRITE(VPIN_MANUAL_BUTTON) {
  int buttonState = param.asInt();

  if (manualMode) {
    // Only works in Manual Mode
    bool newMotorState = (buttonState == 1);
    
    // Only change if different
    if (newMotorState != motorState) {
      motorState = newMotorState;
      digitalWrite(RELAY, motorState ? LOW : HIGH);  // Active LOW relay
      Blynk.virtualWrite(VPIN_MOTOR, motorState ? 1 : 0);
      Serial.print(motorState ? "🚰 Motor ON (Manual)" : "⏹️ Motor OFF (Manual)");
      Serial.print(" at ");
      Serial.print(waterLevel);
      Serial.println("%");
    }
  } else {
    // If in Auto mode, ignore manual button and reset it
    Blynk.virtualWrite(VPIN_MANUAL_BUTTON, 0);
    Serial.println("❌ Manual button ignored — Auto mode is active");
  }
}

void setup() {
  Serial.begin(9600);
  delay(100);
  
  pinMode(TRIG, OUTPUT);
  pinMode(ECHO, INPUT);
  pinMode(RELAY, OUTPUT);
  
  digitalWrite(RELAY, HIGH); // Motor OFF at start
  
  // ========== WiFi Connection ==========
  Serial.println("📡 Connecting to WiFi...");
  WiFi.begin(ssid, pass);
  
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  
  Serial.println();
  Serial.println("✅ WiFi Connected!");
  Serial.print("📶 IP Address: ");
  Serial.println(WiFi.localIP());
  
  // ========== Blynk Connection ==========
  Serial.println("🔗 Connecting to Blynk...");
  Blynk.config(auth);
  Blynk.connect();
  
  Serial.println("✅ System Started: Sensor ON, Checking Level...");
  Serial.print("📊 Thresholds: ON ≤ ");
  Serial.print(MOTOR_ON_THRESHOLD);
  Serial.print("% | OFF ≥ ");
  Serial.print(MOTOR_OFF_THRESHOLD);
  Serial.println("%");
}

void loop() {
  // ========== WiFi Status Check ==========
  static bool wasConnected = true;
  
  if (WiFi.status() != WL_CONNECTED) {
    if (wasConnected) {
      Serial.println("❌ WiFi Disconnected!");
      wasConnected = false;
    }
    Serial.println("📡 Reconnecting to WiFi...");
    WiFi.reconnect();
    delay(5000);
    return;
  } else {
    if (!wasConnected) {
      Serial.println("✅ WiFi Reconnected!");
      wasConnected = true;
    }
  }
  
  Blynk.run();
  
  // ========== Non-blocking Timing ==========
  if (millis() - lastReadTime < READ_INTERVAL) {
    return; // Skip this iteration if not enough time has passed
  }
  lastReadTime = millis();
  
  // ========== Skip sensor reading in Manual Mode (except for safety) ==========
  if (manualMode) {
    // Only read sensor for safety check in manual mode
    digitalWrite(TRIG, LOW);
    delayMicroseconds(2);
    digitalWrite(TRIG, HIGH);
    delayMicroseconds(10);
    digitalWrite(TRIG, LOW);
    
    duration = pulseIn(ECHO, HIGH, 25000);
    
    if (duration > 0 && duration < 24000) {
      distance = duration * 0.034 / 2;
      
      if (distance >= 1 && distance <= 50) {
        waterLevel = map(distance, TANK_HEIGHT, 0, 0, 100);
        waterLevel = constrain(waterLevel, 0, 100);
        Blynk.virtualWrite(VPIN_LEVEL, waterLevel);
        
        // SAFETY: Force motor OFF at 95% in manual mode
        if (motorState && waterLevel >= 95) {
          digitalWrite(RELAY, HIGH);
          motorState = false;
          Blynk.virtualWrite(VPIN_MOTOR, 0);
          Blynk.virtualWrite(VPIN_MANUAL_BUTTON, 0);
          Serial.println("🚨 SAFETY: Motor stopped (95% full - overflow protection!)");
        }
      }
    }
    return; // EXIT - Don't run any auto logic
  }
  
  // ========== SENSOR ACTIVE PHASE (AUTO MODE ONLY) ==========
  if (sensorActive) {
    
    // -------- Read Ultrasonic Sensor --------
    digitalWrite(TRIG, LOW);
    delayMicroseconds(2);
    digitalWrite(TRIG, HIGH);
    delayMicroseconds(10);
    digitalWrite(TRIG, LOW);
    
    duration = pulseIn(ECHO, HIGH, 25000); // 25ms timeout
    
    // -------- Sensor Error Handling --------
    if (duration == 0 || duration > 24000) {
      Serial.println("❌ Sensor timeout/error - skipping reading");
      return;
    }
    
    distance = duration * 0.034 / 2;
    
    // -------- Validate Distance Reading --------
    if (distance < 1 || distance > 50) {
      Serial.print("❌ Invalid distance: ");
      Serial.print(distance);
      Serial.println(" cm - skipping");
      return;
    }
    
    // -------- Calculate Water Level --------
    waterLevel = map(distance, TANK_HEIGHT, 0, 0, 100);
    waterLevel = constrain(waterLevel, 0, 100);
    
    Serial.print("📏 Distance: ");
    Serial.print(distance);
    Serial.print(" cm | 💧 Water Level: ");
    Serial.print(waterLevel);
    Serial.println("%");
    
    Blynk.virtualWrite(VPIN_LEVEL, waterLevel);
    
    // -------- Motor Control Logic with Hysteresis --------
    
    // Turn ON motor when water is LOW (≤80%)
    if (waterLevel <= MOTOR_ON_THRESHOLD && !motorState) {
      digitalWrite(RELAY, LOW);  // Active LOW relay
      motorState = true;
      Blynk.virtualWrite(VPIN_MOTOR, 1);
      Serial.print("🚰 Motor ON (Water level at ");
      Serial.print(waterLevel);
      Serial.println("%)");
    }
    
    // Turn OFF motor when water is FULL (≥90%)
    else if (waterLevel >= MOTOR_OFF_THRESHOLD && motorState) {
      digitalWrite(RELAY, HIGH); // Active LOW relay
      motorState = false;
      Blynk.virtualWrite(VPIN_MOTOR, 0);
      Serial.print("✅ Tank FULL (");
      Serial.print(waterLevel);
      Serial.println("%) — Motor OFF");
      
      // Start 20-second pause
      sensorActive = false;
      delayStartTime = millis();
      Serial.println("⏸️ Sensor paused for 20 seconds...");
    }
    
  } 
  // ========== SENSOR OFF PHASE (20-second pause) ==========
  else {
    
    // Check if 20 seconds have passed
    if (millis() - delayStartTime >= PAUSE_TIME) {
      // Only resume if in Auto mode
      if (!manualMode) {
        Serial.println("⏱️ Pause complete — Resuming sensor...");
        sensorActive = true;
      }
    }
  }
}