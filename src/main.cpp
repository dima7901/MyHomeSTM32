#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_AHTX0.h>
#include <Adafruit_BME280.h>
#include <SoftwareSerial.h>

//===== Объявление объектов датчиков =====================//

Adafruit_AHTX0 aht20;
Adafruit_BME280 bme280;
bool aht20_present = false;
bool bme280_present = false;

//======= Параметры системы =============================//

uint8_t settemp = 20;
uint8_t settemp1 = 20;
uint8_t settemp_st_ok,settemp1_st_ok;
//======= Переменные ESP8266 ============================//

float bmeT, bmeH, bmeP;

//======== Переменные для климатических датчиков =======//

float antT, antH;
float bmeT1, bmeH1, bmeP1;

//======================================================//

unsigned long lastRPUpdate = 0;
const unsigned long RP_INTERVAL = 1500;
unsigned long lastBME280Check = 0;
const unsigned long BME280_CHECK_INTERVAL = 180000; // 3 минуты

//======= Переменные для реконнекта датчиков =======================//
bool bme280NeedsReconnect = false;
unsigned long bme280ReconnectTime = 0;

bool aht20NeedsReconnect = false;
unsigned long aht20ReconnectTime = 0;

//========= Пины управления реле =======================//

const int relayBath = PB12;
const int relayRest = PB13;
const int relayPump = PB14;
const int relayDrain = PB15;
const int relayFan = PB2;
// I2C SDA = PB7
// I2C SCL = PB6

//======== Пины расходомеров ===========================//

const int flowMeterMain = PA0;
const int flowMeterFlag = PA1;

//========= Пин датчика влаги ==========================//

const int leakSensorPin = PA4;

//======== Переменные для расхода воды =============================//

volatile int pulseCountMain = 0;
volatile int pulseCountFlag = 0;
float flowRate = 0;
float flowRateMinute = 0;
float totalLiters = 0;
bool waterFlowFlag = false;
//==================================================================//

bool settemp_ack_received = false;
bool settemp1_ack_received = false;
unsigned long lastSetTempSendTime = 0;
unsigned long lastSetTemp1SendTime = 0;

unsigned long lastSendTime = 0;
int sendStep = 0;
const unsigned long sendInterval = 10; 


//========== Назначение пинов для UART =============================//

//#define UART_ESP_TX_PIN PA9
//#define UART_ESP_RX_PIN PA10
#define UART_NEXTION_TX_PIN PA2
#define UART_NEXTION_RX_PIN PA3
#define led PC13
//=========== Объявление UART-портов ===============================//

//SoftwareSerial UART_ESP(UART_ESP_RX_PIN, UART_ESP_TX_PIN);    // RX, TX
SoftwareSerial UART_NEXTION(UART_NEXTION_RX_PIN, UART_NEXTION_TX_PIN);    // RX, TX

// Добавляем после объявления переменных, перед функциями
const char* stm32FirmwareVersion = "1.0.2";

//===== Функция для отправки строки на Nextion =====================//
void NEXTION_SendString(const char *ID, const char *string) {
    char buf[50];
    int len = snprintf(buf, sizeof(buf), "%s.txt=\"%s\"", ID, string);
    UART_NEXTION.write((const uint8_t *)buf, len);
    UART_NEXTION.write(0xFF);
    UART_NEXTION.write(0xFF);
    UART_NEXTION.write(0xFF);
}

//===== Функция для отправки числового значения на Nextion =========//

void NEXTION_SendNum(const char *obj, int32_t num) {
    char buf[30];
    int len = snprintf(buf, sizeof(buf), "%s.val=%ld", obj, num);
    UART_NEXTION.write((const uint8_t *)buf, len);
    UART_NEXTION.write(0xFF);
    UART_NEXTION.write(0xFF);
    UART_NEXTION.write(0xFF);
}

//===== Функция для отправки состояния реле на Nextion =============//

void NEXTION_SendRelayState(const char *obj, int32_t state) {
    char buf[30];
    int len = snprintf(buf, sizeof(buf), "%s=%ld", obj, state);
    UART_NEXTION.write((const uint8_t *)buf, len);
    UART_NEXTION.write(0xFF);
    UART_NEXTION.write(0xFF);
    UART_NEXTION.write(0xFF);
}

//===== Функция для отправки произвольной команды на Nextion =======//

void NEXTION_SendCommand(const char *string) {
    UART_NEXTION.print(string);
    UART_NEXTION.write(0xFF);
    UART_NEXTION.write(0xFF);
    UART_NEXTION.write(0xFF);
}

//====== Функция для отправки строки на ESP ====================//

void ESP_SendString(const char *ID, const char *string) {
    char buf[50];
    int len = snprintf(buf, sizeof(buf), "%s.txt=\"%s\"", ID, string);
    Serial.write((const uint8_t *)buf, len);
    Serial.write(0x0D);
    Serial.write(0x0A);
}

//==== Функция для отправки числового значения на ESP ==========//

void ESP_SendNum(const char *obj, int32_t num) {
    char buf[30];
    int len = snprintf(buf, sizeof(buf), "%s=%ld", obj, num);
    Serial.write((const uint8_t *)buf, len);
    Serial.write(0x0D);
    Serial.write(0x0A);
}

//==== Функция для отправки произвольной команды на ESP ========//

void ESP_SendCommand(const char *string) {
    if (string != NULL) {
        Serial.print(string);
        Serial.write('\r');  // 0x0D - carriage return
        Serial.write('\n');  // 0x0A - line feed
    }
}

//==== Функция для обработки импульсов основного расходомера =======//

void pulseMain() {
  pulseCountMain++;
}

//==== Функция для обработки импульсов флагового расходомера =======//

void pulseFlag() {
  pulseCountFlag++;
}

//==============Отправка данных в Nextion ==========================//

void sendUARTData() {
    // Отправка версии прошивки
    
    
    // Отправка данных на Nextion
    NEXTION_SendNum("antT", antT);
    NEXTION_SendNum("antH", antH);
    NEXTION_SendNum("bmeT1", bmeT1);
    NEXTION_SendNum("bmeH1", bmeH1);
    NEXTION_SendNum("bmeP1", bmeP1);
    NEXTION_SendNum("flowRate", flowRate);
    NEXTION_SendNum("totalLiters", totalLiters);

    // Отправка состояния реле на Nextion
   // NEXTION_SendRelayState("bath", digitalRead(relayBath));
    //NEXTION_SendRelayState("rest", digitalRead(relayRest));
    //NEXTION_SendRelayState("pump", digitalRead(relayPump));
    //NEXTION_SendRelayState("drain", digitalRead(relayDrain));

    // Отправка данных на ESP
 
      ESP_SendNum("antT", antT);
      delay(15);
      ESP_SendNum("antH", antH);
      delay(15);
      ESP_SendNum("bmeT1", bmeT1);
      delay(15);
      ESP_SendNum("bmeH1", bmeH1);
      delay(15);
      ESP_SendNum("bmeP1", bmeP1);
      delay(15);
      ESP_SendNum("totalLiters", totalLiters);
      delay(15);
      ESP_SendString("stm32ver", stm32FirmwareVersion);
  
       
    // Отправка состояния реле на ESP
    //ESP_SendNum("relayBath", digitalRead(relayBath));
    //ESP_SendNum("relayRest", digitalRead(relayRest));
    //ESP_SendNum("relayPump", digitalRead(relayPump));
    //ESP_SendNum("relayDrain", digitalRead(relayDrain));
}

//=========== Функция для чтения данных с ESP ==================//

void readUARTDataESP() {
    static char buffer[150];
    static uint8_t index = 0;
    static bool waitingForEnd = false;

    while (Serial.available()) {
        char c = Serial.read();

        if (isalnum(c) || waitingForEnd) {
            waitingForEnd = true;

            if (c == '\n' && index > 0 && buffer[index - 1] == '\r') {
                buffer[index - 1] = '\0';
                waitingForEnd = false;
                index = 0;
                
                // Разбиваем строку на отдельные команды (если их несколько)
                char *command = strtok(buffer, "\r\n");
                while (command != NULL) {
                    // Обработка установки температуры для ванной: "settemp=XX"
                    if (strcmp(command, "") != 0) {  // если не (9600);                        // Исправлено: убрана возможная опечатка "bsettemp="
                        if (strstr(command, "settemp=")) {
                           NEXTION_SendCommand("page 3");
                            uint8_t newSetTemp = (uint8_t)atoi(command + 8);
                            if (newSetTemp > 14 && newSetTemp <= 33) {
                                settemp = newSetTemp;
                                NEXTION_SendNum("settemp", settemp);
                                ESP_SendNum("settemp_st_ok", settemp);
                                settemp_ack_received = false; // Сброс подтверждения при изменении
                            }
                        }
                        // Обработка установки температуры для комнаты: "settemp1=XX"
                        else if (strstr(command, "settemp1=")) {
                            NEXTION_SendCommand("page 3");
                            uint8_t newSetTemp1 = (uint8_t)atoi(command + 9);
                            if (newSetTemp1 > 14 && newSetTemp1 <= 33) {
                                settemp1 = newSetTemp1;
                                NEXTION_SendNum("settemp1", settemp1);
                                ESP_SendNum("settemp1_st_ok", settemp1);
                                settemp1_ack_received = false; // Сброс подтверждения при изменении
                            }
                        }
                        // Обработка подтверждения от ESP: "settemp_ok=XX"
                        else if (strstr(command, "settemp_ok=")) {
                            uint8_t receivedValue = (uint8_t)atoi(command + 11);
                            if (receivedValue == settemp) {
                                settemp_ack_received = true;
                            }
                        }
                        // Обработка подтверждения от ESP: "settemp1_ok=XX"
                        else if (strstr(command, "settemp1_ok=")) {
                            uint8_t receivedValue = (uint8_t)atoi(command + 12);
                            if (receivedValue == settemp1) {
                                settemp1_ack_received = true;
                            }
                        }
                        // Обработка других команд, например, bmeT, bmeH, bmeP
                        else if (strstr(command, "bmeT=")) {
                            bmeT = atoi(command + 5);
                            NEXTION_SendNum("bmeT", bmeT);
                        }
                        else if (strstr(command, "bmeH=")) {
                            bmeH = atoi(command + 5);
                            NEXTION_SendNum("bmeH", bmeH);
                        }
                        else if (strstr(command, "bmeP=")) {
                            bmeP = atoi(command + 5);
                            NEXTION_SendNum("bmeP", bmeP);
                        }
                        else if (strstr(command, "rebootSTM32")) {
                          ESP_SendCommand("rebootSTM32_ok");
                          delay(100);
                         NVIC_SystemReset();  
                        }

                    }
                    command = strtok(NULL, "\r\n");
                }
                memset(buffer, 0, sizeof(buffer));
            }
            else if (index < sizeof(buffer) - 1) {
                buffer[index++] = c;
            }
            else {
                index = 0;
                waitingForEnd = false;
            }
        }
    }
}

//======== Функция для чтения данных с Nextion ================

void readUARTDataNEXT() {
    static char buffer[150]; // Буфер для входящих данных
    static uint8_t index = 0;
    static bool waitingForEnd = false;

    while (UART_NEXTION.available()) {
        char c = UART_NEXTION.read();

        // Начало накопления данных
        if (isalnum(c) || waitingForEnd) {
            waitingForEnd = true;

            // Конец команды: \r\n
            if (c == '\n' && index > 0 && buffer[index - 1] == '\r') {
                buffer[index - 1] = '\0'; // Убираем \r
                waitingForEnd = false;   // Завершаем прием
                index = 0;

                // Проверяем полученные данные
                if (strstr(buffer, "settemp.val=")) {
                    uint8_t newSetTemp = (uint8_t)atoi(buffer + 12);
                    if (newSetTemp > 14 && newSetTemp <= 33) {
                        settemp = newSetTemp;
                        ESP_SendNum("settemp", settemp);
                        settemp_ack_received = false;
                    }
                } else if (strstr(buffer, "settemp1.val=")) {
                    uint8_t newSetTemp1 = (uint8_t)atoi(buffer + 13);
                    if (newSetTemp1 > 14 && newSetTemp1 <= 33) {
                        settemp1 = newSetTemp1;
                        ESP_SendNum("settemp1", settemp1);
                        settemp1_ack_received = false;
                    }
                }

                // Очищаем буфер после обработки
                memset(buffer, 0, sizeof(buffer));
            }
            // Накопление данных в буфер
            else if (index < sizeof(buffer) - 1) {
                buffer[index++] = c;
            }
            // Если буфер переполнен, сбрасываем
            else {
                index = 0;
                waitingForEnd = false;
            }
        }
    }
}

//===============================================================//
//===============================================================//

void setup() {
//================== Инициализация UART ========================//
  // Назначение пинов для UART
  pinMode(led, OUTPUT);
  Serial.begin(115200);
  //Serial.println("Starting setup...");

  // Инициализация UART для ESP
  //UART_ESP.begin(9600);
  //Serial.println("UART_ESP initialized");

  // Инициализация UART для Nextion
  UART_NEXTION.begin(9600);
  //Serial.println("UART_NEXTION initialized");

//========== Инициализация Датчиков и I2C =================//
  Wire.begin(PB7, PB6, 40000); // Явное указание пинов SDA и SCL
  //Serial.println("I2C initialized");

  // Проверка наличия AHT20
  if (!aht20.begin()) {
    //Serial.println("Could not find AHT? Check wiring");
  } else {
    aht20_present = true;
    //Serial.println("AHT10 or AHT20 found");
  }

  // Проверка наличия BME280
  if (!bme280.begin(0x76)) {
    //Serial.println("Could not find BME280? Check wiring");
  } else {
    bme280_present = true;
    //Serial.println("BME280 initialized");
  }

//=========== Настройка пинов ===============================//

  pinMode(relayBath, OUTPUT);
  pinMode(relayRest, OUTPUT);
  pinMode(relayPump, OUTPUT);
  pinMode(relayDrain, OUTPUT);
  pinMode(relayFan, OUTPUT);
  pinMode(leakSensorPin, INPUT_PULLUP);
  pinMode(flowMeterMain, INPUT);
  pinMode(flowMeterFlag, INPUT);
  
  digitalWrite(relayPump, HIGH);  // Насос включен
  digitalWrite(relayFan, HIGH);   // Вентилятор включен
  digitalWrite(relayBath, LOW);   // Отопление в ванной выкл.
  digitalWrite(relayRest, LOW);   // Отопление в комнате выкл.
  digitalWrite(relayDrain, LOW);  // Клапан сброса закрыт
  //Serial.println("Pins initialized");
  
//==========Прерывание для расходомеров ===========================//

  attachInterrupt(digitalPinToInterrupt(flowMeterMain), pulseMain, RISING);
  attachInterrupt(digitalPinToInterrupt(flowMeterFlag), pulseFlag, RISING);

//========== Начальная инициализация переменных ====================//

NEXTION_SendNum("settemp", settemp);
NEXTION_SendNum("settemp1", settemp1);
ESP_SendString("stm32ver", stm32FirmwareVersion);

}
//****************************************************************//
//************ ОСНОВНОЙ ЦИКЛ *************************************//
//***************************************************************//

void loop() {
  digitalWrite(led, !digitalRead(led));
  //Serial.println("Loop running...");


  // Чтение данных с датчиков
// Проверка валидности данных AHT20
if (aht20_present) {
  sensors_event_t h, t;
  aht20.getEvent(&h, &t);
  if (isnan(t.temperature) || isnan(h.relative_humidity)) {
    Serial.println("❌ AHT20 данные некорректны, планирую реконнект");
    NEXTION_SendCommand("errorAnt20");
    aht20NeedsReconnect = true;
    aht20ReconnectTime = millis() + 5000; // Через 5 секунд
  } else {
    antT = t.temperature;
    antH = h.relative_humidity;
  }
} else {
  // Если датчик не был инициализирован — попробуем реконнект по таймеру
  if (aht20NeedsReconnect && millis() >= aht20ReconnectTime) {
    aht20NeedsReconnect = false;
    Serial.println("🔄 Пробую реконнект AHT20...");
    aht20_present = aht20.begin();
    if (aht20_present) {
      Serial.println("✅ AHT20 восстановлен");
    } else {
      Serial.println("❌ AHT20 реконнект не удался");
      aht20NeedsReconnect = true; // Повтор через 5 сек
      aht20ReconnectTime = millis() + 5000;
    }
  }
}
  if (bme280_present) {
    bmeT1 = bme280.readTemperature();
    bmeH1 = bme280.readHumidity();
    bmeP1 = bme280.readPressure() / 133.322; // Преобразование в мм рт. ст.
  }
  // В loop() после чтения датчиков:
if (bme280_present && (millis() - lastBME280Check > BME280_CHECK_INTERVAL)) {
    lastBME280Check = millis();
    
    // Проверяем валидность данных
    if (isnan(bmeT1) || isnan(bmeH1) || isnan(bmeP1) || 
        bmeT1 < -40 || bmeT1 > 85 || 
        bmeH1 < 0 || bmeH1 > 100) {
        Serial.println("❌ BME280 данные некорректны, планирую реконнект");
        NEXTION_SendCommand("errorBME280");
        bme280NeedsReconnect = true;
        bme280ReconnectTime = millis() + 3000; // Через 3 секунды
    }
}

//============ Управление отоплением в ванной комнате =======//

  if (antT >= settemp) {
    digitalWrite(relayBath, LOW);
  } else if (antT < settemp - 2) {
    digitalWrite(relayBath, HIGH);
  }

//=========== Управление отоплением в комнате отдыха =======//

  if (bmeT1 >= settemp1) {
    digitalWrite(relayRest, LOW);
  } else if (bmeT1 < settemp1 - 2) {
    digitalWrite(relayRest, HIGH);
  }

//================ Учет расхода воды =========================//

  flowRate = (pulseCountMain / 455.0) * 3600; // Литры в час
  flowRateMinute = flowRate / 60;            // Литры в минуту
  totalLiters += pulseCountMain / 455.0;     // Общий расход воды
  waterFlowFlag = pulseCountFlag > 0;

//============ Сброс счетчиков импульсов ====================//

  pulseCountMain = 0;
  pulseCountFlag = 0;

//================ Защита от протечки =======================//

  if (digitalRead(leakSensorPin) == LOW) {
    digitalWrite(relayPump, LOW);  // Отключить насос
    digitalWrite(relayDrain, HIGH); // Открыть клапан сброса
  } else {
    digitalWrite(relayDrain, LOW); // Закрыть клапан сброса
  }

//============================================================//
  if (millis() - lastRPUpdate >= RP_INTERVAL) {
       lastRPUpdate = millis();
       sendUARTData();
  }
       readUARTDataESP();  // Прием данных с ESP
       readUARTDataNEXT(); // Прием данных с Nextion
       delay(100);
// Если подтверждение не получено (флаг false), повторяем отправку каждые 1000 мс
if (!settemp_ack_received && millis() - lastSetTempSendTime >= 2000) {
    ESP_SendNum("settemp", settemp);
    lastSetTempSendTime = millis();
  }

if (!settemp1_ack_received && millis() - lastSetTemp1SendTime >= 2000) {
    ESP_SendNum("settemp1", settemp1);
    lastSetTemp1SendTime = millis();
  }
  // В loop() где-нибудь в конце:
if (bme280NeedsReconnect && millis() >= bme280ReconnectTime) {
    bme280NeedsReconnect = false;
    Serial.println("🔄 Пробую реконнект BME280...");
    
    // Однократная попытка реконнекта
    bme280_present = bme280.begin(0x76) || bme280.begin(0x77);
    
    if (bme280_present) {
        Serial.println("✅ BME280 восстановлен");
    } else {
        Serial.println("❌ BME280 реконнект не удался");
    }
 }
}


