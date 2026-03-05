#define _DISABLE_TLS_ 
#include <ThingerESP32.h>
#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLEUtils.h>
#include <BLE2902.h>
#include <Wire.h> 
#include <LiquidCrystal_I2C.h>
#include "DHT.h" // Add the DHT Library

// Configuration
#define USER_ID "durgaprasad2976"
#define DEVICE_ID "smart_home"
#define DEVICE_CREDENTIAL "smart_home"
#define SSID "IOT"
#define SSID_PASSWORD "12345678"

// DHT Configuration
#define DHTPIN 4
#define DHTTYPE DHT11
DHT dht(DHTPIN, DHTTYPE);

// Universal Nordic UART UUIDs
#define SERVICE_UUID           "6E400001-B5A3-F393-E0A9-E50E24DCCA9E"
#define CHARACTERISTIC_UUID_RX "6E400002-B5A3-F393-E0A9-E50E24DCCA9E"
#define CHARACTERISTIC_UUID_TX "6E400003-B5A3-F393-E0A9-E50E24DCCA9E"

ThingerESP32 thing(USER_ID, DEVICE_ID, DEVICE_CREDENTIAL);
LiquidCrystal_I2C lcd(0x27, 16, 2);

const int relay1 = 18;
const int relay2 = 19;
bool state1 = false, state2 = false;

void syncHardware() {
    digitalWrite(relay1, state1 ? LOW : HIGH);
    digitalWrite(relay2, state2 ? LOW : HIGH);
}

class MyServerCallbacks: public BLEServerCallbacks {
    void onConnect(BLEServer* pServer) { Serial.println("App Connected"); };
    void onDisconnect(BLEServer* pServer) {
      Serial.println("App Disconnected. Restarting...");
      pServer->getAdvertising()->start(); 
    }
};

class MyCallbacks: public BLECharacteristicCallbacks {
    void onWrite(BLECharacteristic *pCharacteristic) {
      String cmd = String(pCharacteristic->getValue().c_str());
      cmd.trim(); cmd.toLowerCase();
      if (cmd == "turn on bulb") state1 = true;
      else if (cmd == "turn off bulb") state1 = false;
      else if (cmd == "turn on socket") state2 = true;
      else if (cmd == "turn off socket") state2 = false;
      syncHardware();
      thing.stream("Relay1"); thing.stream("Relay2");
    }
};

void BLETask(void * pvParameters) {
  BLEDevice::init("Smart_home");
  BLEServer *pServer = BLEDevice::createServer();
  pServer->setCallbacks(new MyServerCallbacks());
  BLEService *pService = pServer->createService(SERVICE_UUID);
  BLECharacteristic *pRxChar = pService->createCharacteristic(CHARACTERISTIC_UUID_RX, BLECharacteristic::PROPERTY_WRITE);
  pRxChar->setCallbacks(new MyCallbacks());
  BLECharacteristic *pTxChar = pService->createCharacteristic(CHARACTERISTIC_UUID_TX, BLECharacteristic::PROPERTY_NOTIFY);
  pTxChar->addDescriptor(new BLE2902()); 
  pService->start();
  pServer->getAdvertising()->addServiceUUID(SERVICE_UUID);
  pServer->getAdvertising()->start();
  for(;;) { delay(10); }
}

void setup() {
  Serial.begin(115200);
  pinMode(relay1, OUTPUT); pinMode(relay2, OUTPUT);
  syncHardware();
  lcd.init(); lcd.backlight();
  dht.begin(); // Start the DHT sensor

  xTaskCreatePinnedToCore(BLETask, "BLE_Task", 10000, NULL, 1, NULL, 0); 

  thing.add_wifi(SSID, SSID_PASSWORD);

  // Relay Resources
  thing["Relay1"] << [](pson& in){ if(!in.is_empty()) { state1 = in; syncHardware(); } in = state1; };
  thing["Relay2"] << [](pson& in){ if(!in.is_empty()) { state2 = in; syncHardware(); } in = state2; };

  // DHT11 Resource for Dashboard
  thing["dht11"] >> [](pson& out){
      out["temp"] = dht.readTemperature();
      out["humi"] = dht.readHumidity();
  };
}

void loop() {
  thing.handle();
  
  // Display Data on LCD
  float t = dht.readTemperature();
  float h = dht.readHumidity();

  lcd.setCursor(0, 0);
  if(isnan(t) || isnan(h)) {
    lcd.print("Sensor Error   ");
  } else {
    lcd.print("T:" + String(t,1) + "C H:" + String(h,0) + "%    ");
  }

  lcd.setCursor(0, 1);
  lcd.print("B:" + String(state1?"ON ":"OFF") + " S:" + String(state2?"ON ":"OFF") + "  ");
  
  delay(2000); // DHT11 needs at least 2 seconds between readings
}