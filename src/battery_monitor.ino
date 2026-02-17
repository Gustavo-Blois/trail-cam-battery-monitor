/*
 * Trail Camera Battery Monitor
 * 
 * Monitors battery voltage via ADC and transmits status via LoRa.
 * Uses deep sleep for power efficiency in remote deployments.
 * 
 * Hardware: Heltec ESP32 LoRa v3
 * Author: Gustavo Blois
 * License: MIT
 */


#include "LoRaWan_APP.h"
#include "Arduino.h"
#include "driver/rtc_io.h"

// ===== HARDWARE CONFIGURATION =====
#define ADC_PIN                                     1
#define NUM_ADC_SAMPLES 30
// ===== LORA CONFIGURATION =====
#define RF_FREQUENCY                                915000000 // Hz

#define TX_OUTPUT_POWER                             5        // dBm

#define LORA_BANDWIDTH                              0         // [0: 125 kHz,
                                                              //  1: 250 kHz,
                                                              //  2: 500 kHz,
                                                              //  3: Reserved]
#define LORA_SPREADING_FACTOR                       7         // [SF7..SF12]
#define LORA_CODINGRATE                             1         // [1: 4/5,
                                                              //  2: 4/6,
                                                              //  3: 4/7,
                                                              //  4: 4/8]
#define LORA_PREAMBLE_LENGTH                        8         // Same for Tx and Rx
#define LORA_SYMBOL_TIMEOUT                         0         // Symbols
#define LORA_FIX_LENGTH_PAYLOAD_ON                  false
#define LORA_IQ_INVERSION_ON                        false


#define RX_TIMEOUT_VALUE                            1000
#define BUFFER_SIZE                                 30 // Define the payload size here

volatile bool tx_done = false;
volatile bool tx_timeout = false;

char txpacket[BUFFER_SIZE];
char rxpacket[BUFFER_SIZE];

double txNumber;

bool lora_idle=true;

static RadioEvents_t RadioEvents;
void OnTxDone( void );
void OnTxTimeout( void );

void setup() {
    Serial.begin(115200);
    Mcu.begin(HELTEC_BOARD,SLOW_CLK_TPYE);
	
    txNumber=0;

    RadioEvents.TxDone = OnTxDone;
    RadioEvents.TxTimeout = OnTxTimeout;
    
    Radio.Init( &RadioEvents );
    Radio.SetChannel( RF_FREQUENCY );
    Radio.SetTxConfig( MODEM_LORA, TX_OUTPUT_POWER, 0, LORA_BANDWIDTH,
                                   LORA_SPREADING_FACTOR, LORA_CODINGRATE,
                                   LORA_PREAMBLE_LENGTH, LORA_FIX_LENGTH_PAYLOAD_ON,
                                   true, 0, 0, LORA_IQ_INVERSION_ON, 3000 ); 
   }



void loop()
{
	if(lora_idle == true)
	{
		txNumber += 0.01;
    int bat = GetBat(ADC_PIN);
    Serial.printf("Battery is %d%%",bat);
		sprintf(txpacket,"The Battery is %d%%",bat);
		Serial.printf("\r\nsending packet \"%s\" , length %d\r\n",txpacket, strlen(txpacket));
    tx_done = false;
    tx_timeout = false;
		Radio.Send( (uint8_t *)txpacket, strlen(txpacket) ); //send the package out	
    lora_idle = false;
	}
  Radio.IrqProcess( );
  if (!lora_idle && (tx_done || tx_timeout)) {
    lora_idle = true;
    esp_sleep_enable_timer_wakeup(MicroFromMinutes(10));
    esp_deep_sleep_start();
  }
}


uint64_t MicroFromSeconds(uint64_t seconds){ return seconds * 1000000ULL; }
uint64_t MicroFromMinutes(uint64_t minutes){ return MicroFromSeconds(minutes * 60ULL); }
uint64_t MicroFromHours(uint64_t hours){ return MicroFromSeconds(hours * 3600ULL); }


int GetBat(byte pin){
  return RawToBat(GetRaw(pin,NUM_ADC_SAMPLES));
}


int GetRaw(byte pin, int num_samples){
  int sum = 0;
  for(int i = 0; i < num_samples; i++){
    sum += analogRead(pin);
    
  }
  int average = sum/num_samples; // Reference voltage is 3v3 so maximum reading is 3v3 = 4095 in range 0 to 4095
  return average;
}
/**
 * Converts raw ADC reading to battery percentage
 * Thresholds determined empirically from camera behavior
 */
int RawToBat(int raw){
  if (raw >= 767) {
    return 100;
  } else if (raw >= 715) {
    return 80;
  } else if (raw >= 652) {
    return 50;
  } else if (raw >= 615) {
    return 25;
  } else if (raw >= 505) {
    return 10;
  } else {
    return 0;
  }
}
// ========== ADC VALUES =============
// 767 -> 100%
// 715 -> 80%
//  652 -> 50%
// 615 -> 25%
//  505 -> Critically low
// 409 -> shutdown
void OnTxDone( void )
{
  tx_done = true;
  Radio.Sleep();
	Serial.println("TX done......");
}

void OnTxTimeout( void )
{
    tx_timeout = true;
    Radio.Sleep( );
    Serial.println("TX Timeout......");
}
