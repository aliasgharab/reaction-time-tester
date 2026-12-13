/**********************************************************************
  Project Name: Reaction Time Tester
  Description : Uses a joystick to check your reaction time by matching it with the corresponding lit LED
  Author: Ali Asghar Bundookwalla
  Modification: 11/20/25

  Current Phase: Getting functionalities of all components working
  Current Task: Implement FreeRTOS tasks for seperate tasks handling (LED switching, current position getting, sound updating, lcd updating)
  Task List:
  - Mess around with speaker as well, what option is best for implementation (custom sound?)
  - Add custom sound using sd card
  - Start planning the reaction testing sequence
  - Migrating to more proffesional file structure (controller files?, header files)
  -
  -
  -
  -
  -
  -.... eventually start making the PCB (KiCAD?)
**********************************************************************/




#include <Wire.h> 
#include <LiquidCrystal_I2C.h>
#include "Freenove_WS2812_Lib_for_ESP32.h"
#include <Arduino_FreeRTOS.h>
#include <semphr.h>

LiquidCrystal_I2C lcd(0x27,16,2); 

#define VRY_PIN 36
#define VRX_PIN 39
#define LED_COUNT 8
#define LED_PIN 2
#define BUZZER_PIN 4
#define SPEAKER_PIN 15
#define INTERRUPT_PIN 5

#define CHANNEL 0
#define SAMPLE_COUNT 10
#define DEADZONE 100

void TaskLCD(void *pvParameters);
void TaskLED(void *pvParameters);
void TaskJoystick(void *pvParameters);

Semaphore_t xJoystickMutex;

Freenove_ESP32_WS2812 strip = Freenove_ESP32_WS2812(LED_COUNT, LED_PIN, CHANNEL, TYPE_GRB);

u8_t cyan[3] = {0,255,255};
u8_t magenta[3] = {255,0,255};
volatile u8_t *currentColor = cyan;
typedef enum {
    CYAN,
    MAGENTA
} Color;

//These are the approx. values when the joystick is not moving
int centerX = 1802;
int centerY = 1890;

//For some reason these values dont't change?
int xMax = 4095;
int yMax = 4095;

//current joystick x & y position
int joystickX = 0;
int joystickY = 0;


//return the LED needed to be turned on
int getLED(int x, int y){
  //diff from center
  int diffX = x - centerX;
  int diffY = y - centerY;
  
  // Check if joystick is at center, i.e. joystick is not moving
  if (abs(diffX) < DEADZONE && abs(diffY) < DEADZONE) {
    return -1;
  }
  
  int dirX = 0;
  int dirY = 0;
  
  //Mapping for joystick direction
  //NW--N--NE
  //|-------|
  //W--0,0--E
  //|-------|
  //SW--S--SE

  if (diffX > DEADZONE) dirX = 1;      // Right
  else if (diffX < -DEADZONE) dirX = -1; // Left
  
  if (diffY > DEADZONE) dirY = 1;      // Down
  else if (diffY < -DEADZONE) dirY = -1; // Up
  
  // Map directions to LED number
  // 0=N, 1=NE, 2=E, 3=SE, 4=S, 5=SW, 6=W, 7=NW
  
  if (dirX == 0 && dirY == -1) return 0;   // North
  if (dirX == 1 && dirY == -1) return 1;   // North-East
  if (dirX == 1 && dirY == 0) return 2;    // East
  if (dirX == 1 && dirY == 1) return 3;    // South-East
  if (dirX == 0 && dirY == 1) return 4;    // South
  if (dirX == -1 && dirY == 1) return 5;   // South-West
  if (dirX == -1 && dirY == 0) return 6;   // West
  if (dirX == -1 && dirY == -1) return 7;  // North-West
  
  return -1;
}

// Switch between predefined colors
void setColor(Color sel) {
    switch(sel) {
        case CYAN:
            currentColor = cyan;
            break;
        case MAGENTA:
            currentColor = magenta;
            break;
        default:
            currentColor = cyan;  // Default
    }
}

volatile u8_t* getColor() {
    return currentColor;
}

// Smooth Analog Read based on sampling 
int smoothAnalogRead(int pin){
  int sum = 0;
  for(int i = 0;i < SAMPLE_COUNT;i++){
    sum += analogRead(pin);
    delay(1);
  }
  return sum / SAMPLE_COUNT;
}

void setLCD(int x, int y){
  lcd.setCursor(0,0);
  lcd.print("x=");
  lcd.setCursor(2,0);
  lcd.print(x);
  
  lcd.setCursor(0,1);
  lcd.print("y=");
  lcd.setCursor(2,1);
  lcd.print(y);

  
}

void buttonISR(){
  if(currentColor == cyan){
    setColor(MAGENTA);
  }
  else{
    setColor(CYAN);
  }
}

void setup() {
  Serial.begin(115200);
  
  lcd.init();
  lcd.backlight();
  lcd.clear();
  
  strip.begin();
  strip.setBrightness(10);

  analogSetAttenuation(ADC_11db);
  pinMode(BUZZER_PIN, OUTPUT);
  pinMode(SPEAKER_PIN, OUTPUT);
  pinMode(INTERRUPT_PIN, INPUT_PULLUP);
  attachInterrupt(digitalPinToInterrupt(INTERRUPT_PIN),buttonISR, FALLING);

  //create mutex for shared data protection
  xJoystickMutex = xSemaphoreCreateMutex();

  if (xJoystickMutex != NULL) {
    xTaskCreatePinnedToCore(
      TaskJoystick,      // Task function
      "Joystick",        // Task name
      2048,              // Stack size
      NULL,              // Parameters
      3,                 // Priority (highest)
      NULL,              // Task handle
      0                  // Core 0
    );

    xTaskCreatePinnedToCore(
      TaskLED,      // Task function
      "LED",        // Task name
      2048,              // Stack size 
      NULL,              // Parameters
      2,                 // Priority
      NULL,              // Task handle
      0                  // Core 0
    );

    xTaskCreatePinnedToCore(
      TaskLCD,      // Task function
      "LCD",        // Task name
      2048,              // Stack size 
      NULL,              // Parameters
      1,                 // Priority
      NULL,              // Task handle
      0                  // Core 0
    );
  
  }
}


// void loop() {

//   strip.begin();
//   lcd.clear();

//   volatile u8_t* color = getColor();
//   joystickX = smoothAnalogRead(VRX_PIN);
//   joystickY = smoothAnalogRead(VRY_PIN);

//   if (getLED(joystickX,joystickY) != -1){
//     strip.setLedColorData(getLED(joystickX,joystickY), color[0], color[1], color[2]);
//   }
  
//   strip.show();

//   setLCD(joystickX, joystickY);

//   delay(10);

// }

void loop() {
  // Empty - FreeRTOS tasks handle everything
  vTaskDelay(1000 / portTICK_PERIOD_MS);
}

// Task 1: Read joystick position
void TaskJoystick(void *pvParameters) {
  (void) pvParameters;
  
  while(1) {
    // Read joystick values
    int x = smoothAnalogRead(VRX_PIN);
    int y = smoothAnalogRead(VRY_PIN);
    
    // Protect shared variables with mutex
    if (xSemaphoreTake(xJoystickMutex, portMAX_DELAY) == pdTRUE) {
      joystickX = x;
      joystickY = y;
      currentLED = getLED(x, y);
      xSemaphoreGive(xJoystickMutex);
    }
    
    vTaskDelay(10 / portTICK_PERIOD_MS);  // Update every 10ms
  }
}

// Task 2: Update LED strip
void TaskLED(void *pvParameters) {
  (void) pvParameters;
  
  while(1) {
    int ledToLight = -1;
    volatile u8_t* color = getColor();
    
    // Get joystick data with mutex protection
    if (xSemaphoreTake(xJoystickMutex, portMAX_DELAY) == pdTRUE) {
      ledToLight = currentLED;
      xSemaphoreGive(xJoystickMutex);
    }
    
    // Clear all LEDs first
    for(int i = 0; i < LED_COUNT; i++) {
      strip.setLedColorData(i, 0, 0, 0);
    }
    
    // Light up the current LED if valid
    if (ledToLight != -1 && ledToLight < LED_COUNT) {
      strip.setLedColorData(ledToLight, color[0], color[1], color[2]);
    }
    
    strip.show();
    vTaskDelay(20 / portTICK_PERIOD_MS);  // Update every 20ms
  }
}

// Task 3: Update LCD display
void TaskLCD(void *pvParameters) {
  (void) pvParameters;
  
  while(1) {
    int x = 0, y = 0;
    
    // Get joystick data with mutex protection
    if (xSemaphoreTake(xJoystickMutex, portMAX_DELAY) == pdTRUE) {
      x = joystickX;
      y = joystickY;
      xSemaphoreGive(xJoystickMutex);
    }
    
    // Update LCD
    lcd.setCursor(0,0);
    lcd.print("x=");
    lcd.print(x);
    lcd.print("        ");  // Clear remaining characters
    
    lcd.setCursor(0,1);
    lcd.print("y=");
    lcd.print(y);
    lcd.print("        ");
    
    vTaskDelay(100 / portTICK_PERIOD_MS);  // Update every 100ms (LCD is slow)
  }
}

