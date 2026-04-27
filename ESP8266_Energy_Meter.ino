#include <ESP8266WiFi.h>
#include <ESP8266HTTPClient.h>
#include <WiFiClient.h>
#include <ArduinoJson.h>

// إعدادات WiFi
const char* ssid = "Your_WiFi_SSID";
const char* password = "Your_WiFi_Password";

// إعدادات API
const char* serverUrl = "http://your-server.com/api/submit_reading.php";
const char* commandsUrl = "http://your-server.com/api/get_commands.php";

// تعريف الأطراف
#define ACS712_PIN A0      // منفذ قراءة التيار
#define ZMPT101B_PIN A0    // منفذ قراءة الجهد (يمكن استخدام منفذ آخر)
#define RELAY_PIN D1       // منفذ الريلاي
#define LED_PIN D4         // LED مؤشر

// ثوابت القياس
const float VOLTAGE_CALIBRATION = 112.0;    // معايرة الجهد
const float CURRENT_CALIBRATION = 0.066;    // معايرة التيار (ACS712 30A)
const int SAMPLES = 1000;                   // عدد العينات للقياس
const float VREF = 3.3;                     // جهد المرجع (3.3V لـ NodeMCU)

// متغيرات النظام
String meterID = "METER_001";
float totalEnergy = 0.0;    // إجمالي الطاقة المستهلكة (Wh)
unsigned long lastSendTime = 0;
const long sendInterval = 5000;  // إرسال كل 5 ثواني

// متغيرات القياس
float voltageRMS = 0;
float currentRMS = 0;
float realPower = 0;
float apparentPower = 0;
float powerFactor = 0;

void setup() {
  Serial.begin(115200);
  
  // تهيئة الأطراف
  pinMode(RELAY_PIN, OUTPUT);
  pinMode(LED_PIN, OUTPUT);
  digitalWrite(RELAY_PIN, HIGH);  // تشغيل التيار افتراضيًا
  digitalWrite(LED_PIN, LOW);
  
  // الاتصال بالWiFi
  connectToWiFi();
  
  // إقلاع النظام
  Serial.println("\n=== نظام إدارة الطاقة الذكي ===");
  Serial.println("مصمم لشركة الكهرباء المصغرة");
  Serial.print("رقم العداد: ");
  Serial.println(meterID);
}

void loop() {
  // قراءة القيم الكهربائية
  measureVoltageCurrent();
  calculatePower();
  calculateEnergy();
  
  // التحقق من الأوامر المعلقة كل دقيقة
  if (millis() - lastSendTime > 60000) {
    checkPendingCommands();
    lastSendTime = millis();
  }
  
  // إرسال القراءات إلى السيرفر
  if (millis() - lastSendTime > sendInterval) {
    sendReadingsToServer();
    lastSendTime = millis();
  }
  
  // تشغيل/إطفاء LED للإشارة للحالة
  digitalWrite(LED_PIN, !digitalRead(LED_PIN));
  delay(100);
}

// دالة الاتصال بالWiFi
void connectToWiFi() {
  Serial.print("الاتصال بـ ");
  Serial.println(ssid);
  
  WiFi.begin(ssid, password);
  
  int attempts = 0;
  while (WiFi.status() != WL_CONNECTED && attempts < 20) {
    delay(500);
    Serial.print(".");
    attempts++;
  }
  
  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("\n✓ متصل بالWiFi!");
    Serial.print("IP Address: ");
    Serial.println(WiFi.localIP());
  } else {
    Serial.println("\n✗ فشل الاتصال بالWiFi!");
  }
}

// قياس الجهد والتيار
void measureVoltageCurrent() {
  float voltageSum = 0;
  float currentSum = 0;
  
  for (int i = 0; i < SAMPLES; i++) {
    // قراءة الجهد
    int voltageRaw = analogRead(ZMPT101B_PIN);
    float voltageInstant = (voltageRaw * VREF / 1024.0) * VOLTAGE_CALIBRATION;
    voltageSum += sq(voltageInstant);
    
    // قراءة التيار
    int currentRaw = analogRead(ACS712_PIN);
    float currentInstant = (currentRaw * VREF / 1024.0 - VREF/2) / CURRENT_CALIBRATION;
    currentSum += sq(currentInstant);
    
    delayMicroseconds(100);
  }
  
  // حساب القيمة الفعالة (RMS)
  voltageRMS = sqrt(voltageSum / SAMPLES);
  currentRMS = sqrt(currentSum / SAMPLES);
  
  // تطبيق حدود معقولة
  if (voltageRMS < 10) voltageRMS = 0;
  if (currentRMS < 0.1) currentRMS = 0;
}

// حساب الطاقة
void calculatePower() {
  realPower = voltageRMS * currentRMS;  // الطاقة الفعالة (W)
  apparentPower = realPower;            // الطاقة الظاهرية (VA)
  powerFactor = (currentRMS > 0) ? realPower / apparentPower : 0;
}

// حساب الطاقة المستهلكة
void calculateEnergy() {
  unsigned long currentTime = millis();
  static unsigned long lastCalcTime = 0;
  
  if (lastCalcTime > 0) {
    float timeDiff = (currentTime - lastCalcTime) / 3600000.0;  // بالساعات
    float energyIncrement = realPower * timeDiff;  // بالواط-ساعة
    totalEnergy += energyIncrement / 1000.0;       // بالكيلوواط-ساعة
  }
  
  lastCalcTime = currentTime;
}

// إرسال القراءات إلى السيرفر
void sendReadingsToServer() {
  if (WiFi.status() != WL_CONNECTED) {
    connectToWiFi();
    return;
  }
  
  WiFiClient client;
  HTTPClient http;
  
  http.begin(client, serverUrl);
  http.addHeader("Content-Type", "application/json");
  
  // إنشاء JSON للقراءات
  DynamicJsonDocument doc(512);
  doc["meter_id"] = meterID;
  doc["voltage"] = voltageRMS;
  doc["current"] = currentRMS;
  doc["energy"] = totalEnergy;
  doc["temperature"] = readTemperature();  // إذا كان هناك مستشعر حرارة
  doc["timestamp"] = getCurrentTime();
  
  String jsonString;
  serializeJson(doc, jsonString);
  
  int httpCode = http.POST(jsonString);
  
  if (httpCode > 0) {
    String response = http.getString();
    DynamicJsonDocument resDoc(256);
    deserializeJson(resDoc, response);
    
    if (resDoc["success"]) {
      Serial.println("✓ تم إرسال القراءات بنجاح");
      
      // معالجة الأوامر المرسلة
      if (resDoc.containsKey("pending_commands")) {
        JsonArray commands = resDoc["pending_commands"];
        executeCommands(commands);
      }
    }
  } else {
    Serial.println("✗ فشل إرسال القراءات");
  }
  
  http.end();
}

// التحقق من الأوامر المعلقة
void checkPendingCommands() {
  WiFiClient client;
  HTTPClient http;
  
  String url = String(commandsUrl) + "?meter_id=" + meterID;
  http.begin(client, url);
  
  int httpCode = http.GET();
  
  if (httpCode == 200) {
    String response = http.getString();
    DynamicJsonDocument doc(256);
    deserializeJson(doc, response);
    
    if (doc.containsKey("commands")) {
      JsonArray commands = doc["commands"];
      executeCommands(commands);
    }
  }
  
  http.end();
}

// تنفيذ الأوامر
void executeCommands(JsonArray commands) {
  for (JsonObject cmd : commands) {
    String cmdType = cmd["command_type"].as<String>();
    String cmdValue = cmd["command_value"].as<String>();
    int cmdId = cmd["command_id"];
    
    Serial.print("تنفيذ الأمر: ");
    Serial.println(cmdType);
    
    if (cmdType == "RELAY_ON") {
      digitalWrite(RELAY_PIN, HIGH);
      Serial.println("✓ تم تشغيل التيار");
    } 
    else if (cmdType == "RELAY_OFF") {
      digitalWrite(RELAY_PIN, LOW);
      Serial.println("✓ تم فصل التيار");
    }
    
    // تأكيد تنفيذ الأمر للسيرفر
    confirmCommandExecution(cmdId);
  }
}

// تأكيد تنفيذ الأمر
void confirmCommandExecution(int commandId) {
  WiFiClient client;
  HTTPClient http;
  
  String url = "http://your-server.com/api/confirm_command.php";
  http.begin(client, url);
  http.addHeader("Content-Type", "application/json");
  
  DynamicJsonDocument doc(128);
  doc["command_id"] = commandId;
  doc["status"] = "executed";
  
  String jsonString;
  serializeJson(doc, jsonString);
  http.POST(jsonString);
  http.end();
}

// قراءة درجة الحرارة (إذا كان هناك مستشعر)
float readTemperature() {
  // هنا يمكنك إضافة كود قراءة مستشعر الحرارة
  return 25.0;  // قيمة افتراضية
}

// الحصول على الوقت الحالي
String getCurrentTime() {
  // يمكن استخدام NTP للحصول على الوقت الحقيقي
  // هنا نرجع وقت محلي
  unsigned long currentMillis = millis();
  unsigned long seconds = currentMillis / 1000;
  unsigned long minutes = seconds / 60;
  unsigned long hours = minutes / 60;
  
  char timeStr[20];
  sprintf(timeStr, "%02lu:%02lu:%02lu", hours % 24, minutes % 60, seconds % 60);
  return String(timeStr);
}