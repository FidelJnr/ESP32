/**
 * PROYECTO: Luces Auto + Animación de Inicio (Intro)
 * HARDWARE: ESP32 (30 pines) + Tira 7 LEDs en PIN 4
 * * * SECUENCIA:
 * 1. Al encender -> Ejecuta animación de "Carga" (Intro).
 * 2. Entra en modo espera -> Arcoíris.
 * 3. Obedece comandos Bluetooth (Freno, Reversa, Direccionales,izquierda y derecha).
 */

#include <Arduino.h>
#include <Adafruit_NeoPixel.h>
#include "BluetoothSerial.h"

// --- CONFIGURACIÓN ---
#define LED_PIN     4      // Pin de datos (D4)
#define NUM_LEDS    7      // Total de LEDs
#define SECTION     2      // LEDs por lado para freno/direccional

Adafruit_NeoPixel strip(NUM_LEDS, LED_PIN, NEO_GRB + NEO_KHZ800);
BluetoothSerial SerialBT;

// --- ESTADOS ---
volatile bool state_Reverse = false;  // B
volatile bool state_Intermit = false; // I
volatile bool state_Left = false;     // L
volatile bool state_Right = false;    // R
volatile bool state_Stop = false;     // S

// Colores
uint32_t cRed, cAmber, cWhite, cBlue, cOff;

// --- PROTOTIPOS ---
void TaskInput(void *pvParameters);
void TaskLeds(void *pvParameters);
void introAnimation(); // <--- NUEVA FUNCIÓN DE INTRO
void pintarIzquierda(uint32_t color);
void pintarDerecha(uint32_t color);

void setup() {
  Serial.begin(115200);
  
  // 1. Iniciar Bluetooth
  SerialBT.begin("ESP32_Proyecto_Final"); 
  Serial.println("Bluetooth Listo");

  // 2. Iniciar LEDs
  strip.begin();
  strip.setBrightness(50);
  strip.show();

  // 3. Definir Colores
  cRed   = strip.Color(255, 0, 0);
  cAmber = strip.Color(255, 160, 0);
  cWhite = strip.Color(255, 255, 255);
  cBlue  = strip.Color(0, 0, 255); // Color para la intro
  cOff   = strip.Color(0, 0, 0);

  // 4. EJECUTAR ANIMACIÓN DE INICIO (Antes de arrancar el sistema)
  introAnimation();

  // 5. Crear Tareas FreeRTOS (El cerebro del sistema)
  xTaskCreate(TaskInput, "InputBT", 2048, NULL, 1, NULL);
  xTaskCreate(TaskLeds,  "LedsLogic", 4096, NULL, 1, NULL);
}

void loop() {
  vTaskDelete(NULL);
}

// --- ANIMACIÓN DE INTRODUCCIÓN ---
void introAnimation() {
  // Efecto: Llenado de barra color Azul (Tipo Carga)
  for(int i=0; i<NUM_LEDS; i++) {
    strip.setPixelColor(i, cBlue);
    strip.show();
    delay(100); // Velocidad de llenado
  }
  delay(500); // Espera lleno
  
  // Efecto: Apagado progresivo
  for(int i=NUM_LEDS-1; i>=0; i--) {
    strip.setPixelColor(i, cOff);
    strip.show();
    delay(50);
  }
  delay(200);
  
  // Parpadeo final en Blanco para decir "LISTO"
  strip.fill(cWhite);
  strip.show();
  delay(200);
  strip.clear();
  strip.show();
}

// --- TAREA DE ENTRADA (Bluetooth) ---
void TaskInput(void *pvParameters) {
  for (;;) {
    if (SerialBT.available()) {
      char rawCmd = SerialBT.read();
      // Filtro para ignorar 'Enters' o espacios vacíos
      if (rawCmd == '\n' || rawCmd == '\r' || rawCmd == ' ') continue; 
      
      char cmd = toupper(rawCmd);
      Serial.printf("Botón presionado: %c\n", cmd);

      // LÓGICA: "El último botón gana"
      // Si activo algo, APAGO TODO LO DEMÁS explícitamente.
      
      switch (cmd) {
        // --- CASO 1: FRENO (S) ---
        case 'S': 
          state_Stop = !state_Stop; // Toggle (Encender/Apagar)
          if (state_Stop) {
             // Si prendo freno, mato todo lo demás
             state_Reverse = false;
             state_Intermit = false;
             state_Left = false;
             state_Right = false;
          }
          break;

        // --- CASO 2: REVERSA (B) ---
        case 'B': 
          state_Reverse = !state_Reverse;
          if (state_Reverse) {
             state_Stop = false;
             state_Intermit = false;
             state_Left = false;
             state_Right = false;
          }
          break;

        // --- CASO 3: INTERMITENTES (I) ---
        case 'I': 
          state_Intermit = !state_Intermit; 
          if (state_Intermit) {
             state_Stop = false;
             state_Reverse = false;
             state_Left = false;
             state_Right = false;
          }
          break;
        
        // --- CASO 4: IZQUIERDA (L) ---
        case 'L': 
          state_Left = !state_Left; 
          if(state_Left) {
             state_Stop = false;
             state_Reverse = false;
             state_Intermit = false; //  Apagar Intermitentes
             state_Right = false; 
          }
          break;
          
        // --- CASO 5: DERECHA (R) ---
        case 'R': 
          state_Right = !state_Right; 
          if(state_Right) {
             state_Stop = false;
             state_Reverse = false;
             state_Intermit = false; //  Apagar Intermitentes
             state_Left = false; 
          }
          break;
      }
      
      // Delay para que no lea el mismo botón 2 veces por error
      vTaskDelay(pdMS_TO_TICKS(200)); 
    }
    vTaskDelay(pdMS_TO_TICKS(20));
  }
}

// --- AUXILIARES ---
void pintarIzquierda(uint32_t color) {
  for(int i=0; i<SECTION; i++) strip.setPixelColor(i, color);
}
void pintarDerecha(uint32_t color) {
  for(int i=NUM_LEDS-SECTION; i<NUM_LEDS; i++) strip.setPixelColor(i, color);
}

// --- TAREA LÓGICA DE LUCES ---
void TaskLeds(void *pvParameters) {
  bool blink = false;
  uint16_t rainbowHue = 0;

  for (;;) {
    strip.clear(); 

    // 1. STOP (S) -> Fijo Rojo
    if (state_Stop) {
      pintarIzquierda(cRed);
      pintarDerecha(cRed);
    }
    // 2. REVERSA (B) -> Parpadeo Blanco
    else if (state_Reverse) {
      if (blink) {
        pintarIzquierda(cWhite);
        pintarDerecha(cWhite);
      }
    }
    // 3. INTERMITENTES (I) -> Parpadeo Ambar
    else if (state_Intermit) {
      if (blink) {
        pintarIzquierda(cAmber);
        pintarDerecha(cAmber);
      }
    }
    // 4. IZQUIERDA (L) -> Izq Parpadea, Der Fija Roja
    else if (state_Left) {
      if (blink) pintarIzquierda(cAmber);
      pintarDerecha(cRed);
    }
    // 5. DERECHA (R) -> Der Parpadea, Izq Fija Roja
    else if (state_Right) {
      if (blink) pintarDerecha(cAmber);
      pintarIzquierda(cRed);
    }
    // 6. DEFAULT -> Arcoíris
    else {
      for(int i=0; i<strip.numPixels(); i++) {
        int pixelHue = rainbowHue + (i * 65536L / strip.numPixels());
        strip.setPixelColor(i, strip.gamma32(strip.ColorHSV(pixelHue)));
      }
      rainbowHue += 256;
    }

    strip.show();
    blink = !blink; 
    vTaskDelay(pdMS_TO_TICKS(150)); 
  }
}