#include "DFRobot_RainfallSensor.h"

DFRobot_RainfallSensor_I2C Sensor(&Wire);

// Global variables for timing and tip counting
unsigned long lastCheckTime = 0;
unsigned long lastRawPrintTime = 0;
long lastRawTips = 0;
long previousMinuteTips = 0; // Store count of the last completed minute

// --- RAIN DROP MODULE CONFIG ---
const int rainPin = 2;     // Digital output (D0 from rain module)
const int buzzerPin = 6;   // Buzzer

// --- ULTRASONIC MODULE CONFIG ---
const int trigPin = 9;
const int echoPin = 10;
const float waterThreshold = 10.0; // cm (if distance < this, alert)

void setup(void)
{
  Serial.begin(115200);

  delay(1000);
  while(!Sensor.begin()){
    Serial.println("Sensor init err!!!");
    delay(1000);
  }
  Serial.print("vid:\t");
  Serial.println(Sensor.vid,HEX);
  Serial.print("pid:\t");
  Serial.println(Sensor.pid,HEX);
  Serial.print("Version:\t");
  Serial.println(Sensor.getFirmwareVersion());
  
  // Initialize baseline
  lastRawTips = Sensor.getRawData();
  lastCheckTime = millis();
  
  // --- RAIN DROP MODULE SETUP ---
  pinMode(rainPin, INPUT);
  
  // --- ULTRASONIC SETUP ---
  pinMode(trigPin, OUTPUT);
  pinMode(echoPin, INPUT);
  
  pinMode(buzzerPin, OUTPUT);
  
  Serial.println("System Started. Monitoring tips per minute AND rain drops AND water level...");
}

void loop()
{
  long currentRawTips = Sensor.getRawData();

  // Print Status every 1 second (1000 ms)
  if (millis() - lastRawPrintTime >= 1000) {
    // Calculate tips so far in this minute
    long tipsSoFar = currentRawTips - lastRawTips;
    if (tipsSoFar < 0) tipsSoFar = 0;

    Serial.print("Tips Count (Current Minute): ");
    Serial.print(tipsSoFar);
    
    // --- ULTRASONIC LOGIC ---
    // 1. Send Pulse
    digitalWrite(trigPin, LOW);
    delayMicroseconds(2);
    digitalWrite(trigPin, HIGH);
    delayMicroseconds(10);
    digitalWrite(trigPin, LOW);
    
    // 2. Read Echo
    long duration = pulseIn(echoPin, HIGH);
    // 3. Calculate Distance
    float distance = duration * 0.034 / 2;
    
    Serial.print(" | Water Dist: ");
    Serial.print(distance);
    Serial.print("cm");

    // --- RAIN DROP MODULE LOGIC ---
    int rainState = digitalRead(rainPin);
    Serial.print(" | Rain Status: ");
    Serial.print(rainState); // 0=Wet, 1=Dry
    Serial.print( " / ");
    
    // --- ALERT DECISION ---
    bool isCloudBurstCondition = false;
    bool isWaterLevelHigh = false;
    
    // Condition A: Raining + High Rate
    if (rainState == LOW) {
       Serial.print("Raining"); 
       if (previousMinuteTips > 6 || tipsSoFar > 6) {
          Serial.print(" [High Intensity]");
          isCloudBurstCondition = true; 
       } else {
          Serial.print(" [Normal Intensity]");
       }
    } else {
       Serial.print("Not Raining");
    }
    
    // Condition B: Water Level too High
    if (distance < waterThreshold && distance > 0) { 
       Serial.print(" [Water High]");
       isWaterLevelHigh = true;
    } else {
       Serial.print(" [Water Safe]");
    }

    // FINAL DECISION: REQUIRE ALL CONDITIONS
    // Trigger ONLY if (High Intensity Rain) AND (Water Level High)
    if (isCloudBurstCondition && isWaterLevelHigh) {
      digitalWrite(buzzerPin, HIGH);
      Serial.println(" -> *** CLOUD BURST CONFIRMED (FLOOD RISK) *** -> ALARM ON");
    } else {
      digitalWrite(buzzerPin, LOW);
      Serial.println(" -> Monitoring...");
    }
    
    lastRawPrintTime = millis();
  }

  // Check if 1 minute (60000 ms) has passed
  if (millis() - lastCheckTime >= 60000) {
    
    // Calculate tips in the last minute using the current reading
    long tipsInLastMinute = currentRawTips - lastRawTips;
    
    // Handle potential overflow or weird initial states
    if (tipsInLastMinute < 0) tipsInLastMinute = 0;

    Serial.print("--- MINUTE REPORT --- Tips in last minute: ");
    Serial.println(tipsInLastMinute);

    // Check Threshold
    if (tipsInLastMinute > 6) {
      Serial.println("!!! CLOUD BURST DETECTED !!!");
    } 
    // "Otherwise don't do" -> We do nothing here.

    // Store this result for the buzzer logic
    previousMinuteTips = tipsInLastMinute;

    // Reset baseline for the next minute
    lastRawTips = currentRawTips;
    lastCheckTime = millis();
  }
  
  // No delay needed, logic is non-blocking, but a small delay helps stability
  delay(10);
}
