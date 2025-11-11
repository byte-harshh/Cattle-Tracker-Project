#include <Adafruit_MPU6050.h>
#include <Adafruit_Sensor.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <TinyGPS++.h>
#include <OneWire.h>
#include <DallasTemperature.h>

#define SCREEN_WIDTH 128  // OLED display width, in pixels
#define SCREEN_HEIGHT 64  // OLED display height, in pixels
#define OLED_RESET -1     // Reset pin # (or -1 if sharing Arduino reset pin)
Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET);

// GPS setup
#define GPS_BAUDRATE 9600  // The default baud rate of Allystar GEM1205 module
#define RX_PIN 16          // Define your RX pin for Serial2 (connect to GPS TX)
#define TX_PIN 17          // Define your TX pin for Serial2 (connect to GPS RX)
TinyGPSPlus gps;           // Create TinyGPS++ object

// Temperature sensor setup
#define ONE_WIRE_BUS 15  // Temperature sensor connected to pin 15
OneWire oneWire(ONE_WIRE_BUS);
DallasTemperature sensors(&oneWire);

// MPU6050 setup
Adafruit_MPU6050 mpu;

// RFID System Variables
char tag1[] = "400036302A6C";  // FINAL RFID Tag
char input[12];
int count = 0;
boolean flag1 = 0;
boolean entry1 = true;

// Battery Voltage Monitoring Variables
#define VOLTAGE_PIN 39  // GPIO 39 (ADC1_3) on ESP32
float adc_voltage = 0.0;
float input_voltage = 0.0;
float R1 = 30000.0;  // Resistor 1 value (in ohms)
float R2 = 7500.0;   // Resistor 2 value (in ohms)
float ref_voltage = 3.3;
int adc_value = 0;
float max_voltage = 4.2;  // Fully charged voltage
float min_voltage = 3.0;  // Minimum voltage before battery is empty

// Timer for GPS output
unsigned long lastPrintTime = 0;           // Variable to store the last time data was printed
const unsigned long printInterval = 1000;  // Interval between GPS prints (in milliseconds)
//-------------------------------------------------------------------------------------------------------
#include <LiquidCrystal_I2C.h>
LiquidCrystal_I2C lcd(0x27, 16, 2);

#include <WiFi.h>
#include <Firebase_ESP_Client.h>
#include "addons/TokenHelper.h"
#include "addons/RTDBHelper.h"

#define WIFI_SSID "Project"
#define WIFI_PASSWORD "Raspberry"
#define API_KEY "AIzaSyBjOlCkfsUabBCFR0ZMyNmvP_-h5fz_l44"
#define DATABASE_URL "https://cattle-tracker-85ef9-default-rtdb.asia-southeast1.firebasedatabase.app/"

//Define Firebase Data object
FirebaseData fbdo;
FirebaseAuth auth;
FirebaseConfig config;

unsigned long sendDataPrevMillis = 0;
bool signupOK = false;

float Acc_X;
float Acc_Y;
float Acc_Z;

float Latitude = 0;
float Longitude = 0;

float battery_percentage = 0;
float Celsius = 0;

int Status;
//=========================================================================================================
void setup() {
  Serial.begin(9600);

  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  Serial.print("Connecting to Wi-Fi");
  while (WiFi.status() != WL_CONNECTED) {
    Serial.print(".");
    delay(300);
  }
  Serial.println();
  Serial.print("Connected with IP: ");
  Serial.println(WiFi.localIP());
  Serial.println();

  config.api_key = API_KEY;
  config.database_url = DATABASE_URL;

  /* Sign up */
  if (Firebase.signUp(&config, &auth, "", "")) {
    Serial.println("ok");
    signupOK = true;
  } else {
    Serial.printf("%s\n", config.signer.signupError.message.c_str());
  }
  config.token_status_callback = tokenStatusCallback;  //see addons/TokenHelper.h
  Firebase.begin(&config, &auth);
  Firebase.reconnectWiFi(true);

  // Initialize OLED display
  if (!display.begin(SSD1306_SWITCHCAPVCC, 0x3C)) {
    Serial.println(F("SSD1306 allocation failed"));
    for (;;)
      ;  // Don't proceed, loop forever
  }

  // Initialize GPS module
  Serial2.begin(GPS_BAUDRATE, SERIAL_8N1, RX_PIN, TX_PIN);
  Serial.println(F("ESP32 - GPS module initialized"));

  // Initialize temperature sensor
  sensors.begin();

  // Initialize MPU6050
  if (!mpu.begin()) {
    Serial.println("Failed to find MPU6050 chip");
    while (1) {
      delay(10);
    }
  }
  Serial.println("MPU6050 Found!");
  mpu.setAccelerometerRange(MPU6050_RANGE_8_G);
  mpu.setGyroRange(MPU6050_RANGE_500_DEG);
  mpu.setFilterBandwidth(MPU6050_BAND_5_HZ);

  // Clear display
  display.clearDisplay();
  display.setTextColor(WHITE);
}
//===================================================================================================
void checkRFID() {
  if (Serial.available()) {
    count = 0;
    while (Serial.available() && count < 12) {
      input[count] = Serial.read();
      count++;
      delay(5);
    }

    if (count == 12) {
      count = 0;
      flag1 = 1;
      while (count < 12 && flag1 != 0) {
        if (input[count] == tag1[count])
          flag1 = 1;
        else
          flag1 = 0;
        count++;
      }

      display.setTextSize(1);
      display.setCursor(90, 0);
      if ((flag1 == 1) && (entry1 == true)) {
        entry1 = false;
        Serial.println("Entry");
        display.print("ENTRY");
        Status = 1;
      } else if ((flag1 == 1) && (entry1 == false)) {
        entry1 = true;
        Serial.println("Exit");
        display.print("EXIT");
        Status = 0;
      } else {
        Serial.println("Access Denied");
        display.print("ACC_D");
      }
      display.display();

      for (count = 0; count < 12; count++) {
        input[count] = 'F';
      }
      count = 0;
    }
  }
}
//=================================================================================================
void checkTemperature() {
  sensors.requestTemperatures();
  Celsius = sensors.getTempCByIndex(0);

  display.setTextSize(1);
  display.setCursor(0, 0);
  display.print("Temp: ");
  display.print(Celsius, 1);  // Print with 1 decimal place
  display.print(" C");
  display.display();

  Serial.print("Temperature: ");
  Serial.print(Celsius);
  Serial.println(" °C");
}
//=================================================================================================
void checkBatteryVoltage() {
  adc_value = analogRead(VOLTAGE_PIN);
  adc_voltage = (adc_value * ref_voltage) / 4095.0;  // 12-bit ADC (0-4095)
  input_voltage = adc_voltage / (R2 / (R1 + R2));
  input_voltage = input_voltage + 0.7;  // Adjust offset if needed

  battery_percentage = ((input_voltage - min_voltage) / (max_voltage - min_voltage)) * 100;
  battery_percentage = constrain(battery_percentage, 0, 100);

  display.setTextSize(1);
  display.setCursor(0, 16);  // Move cursor down for battery info
  display.print("Battery: ");
  display.print(battery_percentage, 0);
  display.print(" %");
  display.display();

  Serial.print("Battery Percentage: ");
  Serial.print(battery_percentage, 0);
  Serial.println(" %");
}
//=================================================================================================
void checkGPS() {
  while (Serial2.available() > 0) {
    char gpsData = Serial2.read();  // Read data from GPS
    gps.encode(gpsData);            // Encode GPS data
  }

  if (millis() - lastPrintTime >= printInterval) {
    lastPrintTime = millis();  // Update the last print time

    display.setTextSize(1);
    display.setCursor(0, 32);  // Move cursor down for GPS info
    if (gps.location.isValid()) {
      display.print("Lat: ");
      display.print(gps.location.lat(), 6);
      display.print(" Lng: ");
      display.print(gps.location.lng(), 6);

      Latitude = gps.location.lat();
      Longitude = gps.location.lng();

    } else {
      display.print("Location: INVALID");
    }
    display.display();
    Serial.print(F("- Latitude: "));
    Serial.println(gps.location.lat(), 6);
    Serial.print(F("- Longitude: "));
    Serial.println(gps.location.lng(), 6);
  }
}
//=================================================================================================
void checkAccelerometer() {
  sensors_event_t a, g, temp;
  mpu.getEvent(&a, &g, &temp);

  display.clearDisplay();
  display.setTextSize(1);
  display.setCursor(0, 0);  // Move cursor down for accelerometer info
  display.print("Accel X: ");
  display.print(a.acceleration.x, 1);
  display.print(" Y: ");
  display.print(a.acceleration.y, 1);
  display.print(" Z: ");
  display.print(a.acceleration.z, 1);
  display.display();

  Acc_X = a.acceleration.x;
  Acc_Y = a.acceleration.y;
  Acc_Z = a.acceleration.z;

  Serial.print("Acc_X:" + String(Acc_X));
  Serial.print("Acc_Y:" + String(Acc_Y));
  Serial.print("Acc_Z:" + String(Acc_Z));

  // Serial.print("Acceleration X: ");
  // Serial.print(a.acceleration.x);
  // Serial.print(", Y: ");
  // Serial.print(a.acceleration.y);
  // Serial.print(", Z: ");
  // Serial.print(a.acceleration.z);
  // Serial.println(" m/s^2");
}
//===========================================================================================================
void loop() {

  display.clearDisplay();
  // Check RFID status
  checkRFID();
  delay(2000);
  // Check temperature
  checkTemperature();
  delay(2000);
  // Monitor battery voltage
  checkBatteryVoltage();
  delay(2000);
  // Check GPS data
  checkGPS();
  delay(2000);
  // Check accelerometer data
  checkAccelerometer();
  delay(2000);
  // Delay to prevent spamming serial and display output
  //----------------------------------------FIREBASE----------------------------------------------------------
  if (Firebase.ready() && signupOK && (millis() - sendDataPrevMillis > 1000 || sendDataPrevMillis == 0)) {
    sendDataPrevMillis = millis();
    //-------------------------------------------------------------
    // Write an Int number on the database path test/int
    if (Firebase.RTDB.setInt(&fbdo, "Acc/x", Acc_X)) {
      Serial.println("PASSED");
      Serial.println("PATH: " + fbdo.dataPath());
      Serial.println("TYPE: " + fbdo.dataType());
    } else {
      Serial.println("FAILED");
      Serial.println("REASON: " + fbdo.errorReason());
    }
    //-------------------------------------------------------------
    if (Firebase.RTDB.setInt(&fbdo, "Acc/y", Acc_Y)) {
      Serial.println("PASSED");
      Serial.println("PATH: " + fbdo.dataPath());
      Serial.println("TYPE: " + fbdo.dataType());
    } else {
      Serial.println("FAILED");
      Serial.println("REASON: " + fbdo.errorReason());
    }
    //-------------------------------------------------------------
    if (Firebase.RTDB.setInt(&fbdo, "Acc/z", Acc_Z)) {
      Serial.println("PASSED");
      Serial.println("PATH: " + fbdo.dataPath());
      Serial.println("TYPE: " + fbdo.dataType());
    } else {
      Serial.println("FAILED");
      Serial.println("REASON: " + fbdo.errorReason());
    }
  }
  //-----------------------------GPS DATA-------------------------
  if (Firebase.RTDB.setInt(&fbdo, "GPS/Lon", Longitude)) {
    Serial.println("PASSED");
    Serial.println("PATH: " + fbdo.dataPath());
    Serial.println("TYPE: " + fbdo.dataType());
  } else {
    Serial.println("FAILED");
    Serial.println("REASON: " + fbdo.errorReason());
  }

  if (Firebase.RTDB.setInt(&fbdo, "GPS/Lat", Latitude)) {
    Serial.println("PASSED");
    Serial.println("PATH: " + fbdo.dataPath());
    Serial.println("TYPE: " + fbdo.dataType());
  } else {
    Serial.println("FAILED");
    Serial.println("REASON: " + fbdo.errorReason());
  }
  //-----------------Battery %% ---------------------------------
  if (Firebase.RTDB.setInt(&fbdo, "Bat%", battery_percentage)) {
    Serial.println("PASSED");
    Serial.println("PATH: " + fbdo.dataPath());
    Serial.println("TYPE: " + fbdo.dataType());
  } else {
    Serial.println("FAILED");
    Serial.println("REASON: " + fbdo.errorReason());
  }
  //----------------- Temperature -------------------------------
  if (Firebase.RTDB.setInt(&fbdo, "Temp", Celsius)) {
    Serial.println("PASSED");
    Serial.println("PATH: " + fbdo.dataPath());
    Serial.println("TYPE: " + fbdo.dataType());
  } else {
    Serial.println("FAILED");
    Serial.println("REASON: " + fbdo.errorReason());
  }
  //----------------- STATUS -------------------------------
  if (Firebase.RTDB.setInt(&fbdo, "Entry", Status)) {
    Serial.println("PASSED");
    Serial.println("PATH: " + fbdo.dataPath());
    Serial.println("TYPE: " + fbdo.dataType());
  } else {
    Serial.println("FAILED");
    Serial.println("REASON: " + fbdo.errorReason());
  }
  //-------------------------------------------------------------
}