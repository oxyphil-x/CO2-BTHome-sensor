#include <Arduino.h>

//======================== setup =========================
#define DEVICE_NAME "CO2-sensor"  // The transmitted name of the sensor

#define VBAT_PIN PIN_031 //battery voltage sensor, connect to battery via an R-divider 3:1 (for example, Bat - 1M - pin - 330k - gnd)
#define V_BAT_CALIBRATION_FACTOR 1.0084 //adjust battery voltage reading by multiplying read voltage and this value
//to calculate the value first measure real battery voltage with a voltmeter, then apply the formula:
//[new_factor]=[real_voltage]*[old_factor]/[displayed_voltage]

#define BUTTON_PIN PIN_020 //control button is connected between this pin and Vbat
#define MOSFET_PIN PIN_022 //power switch, connects battery to VDDH, this pin will be held high by MCU to keep power on
//for this to work the board should be modified according to instructions
//and a power switch circuit added

#define CO2_MID 800 //uncomfortable co2 level
#define CO2_HI 1200 //dangerous co2 level

#define MEASUREMENT_PERIOD 60 //seconds per measurement loop, also affects history storage. Default 60 (1 measurement per minute)
//Because C02 measurement is the main current consumer, this value directly affects battery life almost linearly
//For a 2500 mAh cell you can expect around 2.5 months battery life with value 60,
//around 1 month battery life with value 30, around 5 months with value 120 etc.

//=== history graph ===
//a history period is the smallest time resolution on the graph (one pixel wide)
//it is fixed to 10 minutes or 600 seconds
//in an hour there are 6 periods
//within each period there are multiple samples aggregated,
//each perod is represented on graph as vertical line from min to max value within that period
//this constant defines how many samples per period are aggregated
#define SAMPLES_PER_PERIOD 10 // 600/10=every 60 sec

//this constant defines total history graph length (x axis, in pixels)
//in an hour there are 6 periods
#define HISTORY_HOURS 15 // 15*6 = 90 periods

//#define DISPLAY_VOLTAGE //when uncommented , will display measured voltage in mV on screen

#define DISPLAY_ROTATION 1
#define DISABLE_DIAGNOSTIC_OUTPUT 1  //disables GxEPD2 Serial logging
#define SCD4x_ENABLE_DEBUGLOG 0 //disables SCD4x Serial logging

#define SCD4x_TEMP_OFFSET 4 //SCD4x temperature offset, default 4, increase or decrease value to adjust reading up or down
#define SCD4x_ALTITUDE 160 //SCD4x datasheet says you can set altitude above sea level to increase CO2 measurement accuracy

//select one of displays below
//#include "display_GDEW0213T5D.h"
#include "display_GDEY0213B74.h"

#define MY_SCL_PIN PIN_011 //if needed, can use any pin as SCL. Default:'PIN_WIRE_SCL'
#define MY_SDA_PIN PIN_WIRE_SDA //if needed, can use any pin as SDA. Default:'PIN_WIRE_SDA'

//====================== setup end ==============================

#include <bluefruit.h>

#include "icons.h"

#include <U8g2_for_Adafruit_GFX.h>
U8G2_FOR_ADAFRUIT_GFX u8g2;

#include <Wire.h>
#include <SparkFun_SCD4x_Arduino_Library.h>
SCD4x mySensor;

#include "BTHome.h"
BTHome bthome;

float temp=0;
uint8_t hum=0;
uint16_t co2=0;
float Vbat=4.200;
uint8_t batLevel; //0-4
int batteryPercent;

const byte HISTORY_PERIOD_COUNT=HISTORY_HOURS*6;

class clsHistory {
  //object with ring buffer to store history
    private:
      byte _hi[HISTORY_PERIOD_COUNT]; //local max value of the period
      byte _lo[HISTORY_PERIOD_COUNT]; //local min value of the period
      byte _pos; //current position in buffer
      byte _count; //total periods stored (only effective after reboot before buffer gets filled completely)
      byte _subc; //samples count in current period
      byte _min; //total minimum value across all buffer (to get graph Y lower bound)
      byte _max; //total minimum value across all buffer (to get graph Y upper bound)

      void recalcMinMax() {
        if(_count==0) return;
        _min=255;
        _max=0;
        int idx = _pos;
        for(byte num=0;num<_count;num++) {
          _min=min(_min,_lo[idx]);
          _max=max(_max,_hi[idx]);
          idx--;
          if (idx < 0) {
            idx += HISTORY_PERIOD_COUNT;
          }
        }
      }

    public:
      clsHistory() {
        clear();
      }
      
      void clear() {
        _pos=HISTORY_PERIOD_COUNT-1;
        _count=0;
        _subc=0;
        _min=0;
        _max=1;
      }

      void add(uint16_t v) { //add real value 400-2000, store as byte 0-255
        byte b;

        if(_subc==0) { //new period start
          if (_count<HISTORY_PERIOD_COUNT) {
            _count++;
          }
          _pos++;
          if(_pos==HISTORY_PERIOD_COUNT) {
            _pos=0;
          }
          _hi[_pos]=0;
          _lo[_pos]=255;
        }

        b=map(constrain(v,400,2000),400,2000,0,255); //we can actually store bytes corresponding to real range 400-2000
        _lo[_pos]=min(b,_lo[_pos]);
        _hi[_pos]=max(b,_hi[_pos]);

        recalcMinMax();
        _subc++;
        if(_subc==SAMPLES_PER_PERIOD) {
          _subc=0;
        }
      }

      uint16_t readHi(byte num) { //return real value from byte
        if (num > (_count-1))  {
          return 2000;
        } else {
          int idx = _pos - num;
          if (idx < 0) {
            idx += HISTORY_PERIOD_COUNT;
          }
          return (map(_hi[idx],0,255,400,2000));
        }
      }

      uint16_t readLo(byte num) { //return real value from byte
        if (num > (_count-1))  {
          return 400;
        } else {
          int idx = _pos - num;
          if (idx < 0) {
            idx += HISTORY_PERIOD_COUNT;
          }
          return (map(_lo[idx],0,255,400,2000));
        }
      }

      uint16_t getMin() { //return real value from byte
        return (map(_min,0,255,400,2000));
      }

      uint16_t getMax() { //return real value from byte
        return (map(_max,0,255,400,2000));
      }

      uint16_t count() {
        return _count;
      }
};

clsHistory history;

void setFont(const uint8_t *font) {
  u8g2.setFont(font);
  u8g2.setFontMode(1);                 
  u8g2.setForegroundColor(GxEPD_BLACK);
}

void busyCallback(const void* p)
{
  delay(100); //sleep while display is busy
}

void displayPrepare(){
  display.init(0,false,10,false); // init without forcing first full update
  display.epd2.setBusyCallback(busyCallback);  
  display.setRotation(DISPLAY_ROTATION);
  //display.setPartialWindow(0,0,250,122);
  display.setFullWindow();
  display.fillScreen(GxEPD_WHITE);    
}

void displayDisable(){ //let display sleep and shutdown SPI
  display.hibernate();
  display.end();
  pinMode(PIN_SPI_MISO,INPUT);
  pinMode(PIN_SPI_SCK,INPUT);
  pinMode(PIN_SPI_MOSI,INPUT);
}

void executeMeasurementCycle(){
  Wire.begin();
  mySensor.startLowPowerPeriodicMeasurement();
  delay(4500);
  while (!mySensor.readMeasurement()) {
    delay(250);
  }
  mySensor.stopPeriodicMeasurement(0);

  co2 = constrain(mySensor.getCO2(),400,2000);
  history.add(co2);
  temp = mySensor.getTemperature();
  hum = mySensor.getHumidity();
  
  Wire.end();
  pinMode(MY_SCL_PIN,INPUT);
  pinMode(MY_SDA_PIN,INPUT);
}

void co2Calibrate() {
  byte c=20;  //steps x10 sec
  char buff [5];
  
  Wire.begin();
  mySensor.startLowPowerPeriodicMeasurement();

  while(1) {
    displayPrepare();
    setFont(u8g2_font_victoriamedium8_8u);
    if (c==0) {
      mySensor.stopPeriodicMeasurement(0);
      delay(1000);
      float rslt;
      u8g2.setCursor(30,50);       
      if (mySensor.performForcedRecalibration(420,&rslt)) {
        mySensor.persistSettings(2000);
        u8g2.print("DONE ");
      } else  {
        u8g2.print("ERROR ");
      } 
      u8g2.print(rslt,2);
      display.display(true);
      break;
    } else {
      u8g2.setCursor(10,50);       
      u8g2.print("CALIBRATION IN ");
      itoa(c*10,buff,DEC);
      u8g2.print(buff);
      u8g2.print(" S ...");
      display.display(true);
    }
    displayDisable();
    delay(30000);
    c--;
  }
  delay(10000);
}

void drawFace(uint16_t centerX, uint16_t centerY, uint16_t radius) {
//draw face or empty battery, with center at (centerX,centerY)

  display.fillCircle(centerX, centerY, radius, GxEPD_BLACK);

  if (batLevel == 0) { //draw empty battery inside black circle
    display.fillRect(centerX-30,centerY-15,60,30,GxEPD_WHITE);
    display.fillRect(centerX-35,centerY-5,5,10,GxEPD_WHITE);
    display.fillRect(centerX-27,centerY-12,54,24,GxEPD_BLACK);
    display.drawLine(centerX+10,centerY-20,centerX-10,centerY+20,GxEPD_WHITE);
    display.drawLine(centerX+10+1,centerY-20,centerX-10+1,centerY+20,GxEPD_WHITE);
    display.drawLine(centerX+10-1,centerY-20,centerX-10-1,centerY+20,GxEPD_WHITE);
  } else if (co2 > CO2_HI)  {
    display.fillCircle(centerX-15, centerY-14, 6, GxEPD_WHITE);
    display.fillCircle(centerX+15, centerY-14, 6, GxEPD_WHITE);
    display.drawBitmap(centerX-26, centerY+9,bmp_smile_down,53,17,GxEPD_WHITE);
  } else if (co2 > CO2_MID) {
    display.fillCircle(centerX, centerY, radius-6,GxEPD_WHITE);
    display.fillCircle(centerX-15, centerY-14, 6, GxEPD_BLACK);
    display.fillCircle(centerX+15, centerY-14, 6, GxEPD_BLACK);
    for (int i = (radius-8); i>0; i-=3){
      display.drawCircle(centerX, centerY, i,GxEPD_BLACK);
    }
    display.fillRoundRect(centerX-20,centerY+12,41,6,2,GxEPD_BLACK);
  } else {
    display.fillCircle(centerX, centerY, radius-6,GxEPD_WHITE);
    display.fillCircle(centerX-15, centerY-14, 6, GxEPD_BLACK);
    display.fillCircle(centerX+15, centerY-14, 6, GxEPD_BLACK);
    display.drawBitmap(centerX-26, centerY+9,bmp_smile_up,53,17,GxEPD_BLACK);
  }
}

void drawGraph(uint16_t leftX, uint16_t bottomY, uint16_t height) {
//draw history graph with left bottom corner at (leftX, bottomY)
  
  char buff [5];
    setFont(u8g2_font_6x12_tn);
    display.drawFastVLine(leftX,bottomY-2-height-2,height+2+1,GxEPD_BLACK);
    display.drawFastHLine(leftX,bottomY-2,HISTORY_PERIOD_COUNT+1,GxEPD_BLACK);
    for (byte hour=0;hour<HISTORY_HOURS+1;hour++) { //draw hour ticks
      display.drawFastVLine(leftX+hour*6,bottomY-1,2,GxEPD_BLACK);
    }

    uint16_t maxVal = history.getMax();
    uint16_t minVal = history.getMin();
    uint16_t localMin;
    uint16_t localMax;
    int i;
    for (i=0;i<history.count();i++) {
      localMin=history.readLo(i);
      localMax=history.readHi(i);
      display.drawFastVLine(leftX+HISTORY_PERIOD_COUNT-i,bottomY-4-map(localMax,minVal,maxVal,0,height),max(map(localMax-localMin,0,maxVal-minVal,0,height),1),GxEPD_BLACK);
    }

    u8g2.setCursor(leftX+HISTORY_PERIOD_COUNT+5,bottomY-height+3);          
    itoa(maxVal,buff,DEC);
    u8g2.print(buff);
    u8g2.setCursor(leftX+HISTORY_PERIOD_COUNT+5,bottomY);          
    itoa(minVal,buff,DEC);
    u8g2.print(buff);
#if defined(DISPLAY_VOLTAGE) 
    u8g2.setCursor(DISP_GRAPH_X+10,DISP_GRAPH_Y-20);          
    itoa(Vbat*1000,buff,DEC);
    u8g2.println(buff);
#endif

}

void drawBattery(int16_t BleftX, int16_t BtopY) { 
//draw battery symbol with top left corner at (BleftX,BtopY)
  
  display.drawRect(BleftX+1,BtopY,23,9,GxEPD_BLACK);
  display.drawFastVLine(BleftX,BtopY+2,5,GxEPD_BLACK);

  for (byte i=0;i<batLevel;i++) {
    display.fillRect(BleftX + 3 + 5*(3-i), BtopY + 2, 4, 5, GxEPD_BLACK);
  }
  if (batLevel==0) { //strike through when empty
    display.drawLine(BleftX + 13 + 3, BtopY - 3, BleftX + 13 -4 , BtopY + 8 + 3, GxEPD_BLACK );
  }
}

void drawCO2(uint16_t dotX, uint16_t coBase) {
//draw "CO2 ppm" label starting from dotX with baseline Y at coBase
    char buff [5];
    itoa(co2,buff,DEC);
    setFont(DISP_CO2_FONT);
    uint16_t tbw = u8g2.getUTF8Width(buff);
    u8g2.setCursor(dotX-tbw-2,coBase);       
    u8g2.print(buff);
    display.drawBitmap(dotX+3,coBase-32,bmp_co2_icon,21,20,GxEPD_BLACK);
}

void drawHum(uint16_t dotX, uint16_t dotY) {
//draw humidity value and label with decimal point at (dotX,dotY) 
  char buff [5];
    itoa(hum,buff,DEC);
    setFont(DISP_TEMP_FONT);
    uint16_t tbw = u8g2.getUTF8Width(buff);
    u8g2.setCursor(dotX-tbw-1,dotY);       
    u8g2.print(buff);
    display.drawBitmap(dotX+2,dotY-24,bmp_perc_icon,6,10,GxEPD_BLACK);
    display.drawBitmap(dotX+2,dotY-10,bmp_water_icon,6,10,GxEPD_BLACK);
}

void drawTempAtDot(uint16_t dotX, uint16_t dotY) {
//draw temperature value and label with decimal point at (dotX,dotY) 
    char buff [5];
    itoa(temp,buff,DEC); //print the integer part first
    setFont(DISP_TEMP_FONT);
    uint16_t tbw = u8g2.getUTF8Width(buff);
    u8g2.setCursor(dotX-tbw+2,dotY);       
    u8g2.print(buff);
    u8g2.setCursor(dotX,dotY);             
    u8g2.print(".");
    u8g2.setCursor(dotX+6,dotY);           
    itoa(int(temp * 10) % 10,buff,DEC); //then print the fractional part
    tbw = u8g2.getUTF8Width(buff);
    u8g2.print(buff);
    display.drawBitmap(dotX+tbw+8,dotY-24,bmp_c_icon,12,10,GxEPD_BLACK); 
    display.drawBitmap(dotX+tbw+8,dotY-10,bmp_t_icon,6,10,GxEPD_BLACK);
}

void updateDisplay() {
  static byte runs = 0; //count loops to use full display update each 16th loop
  digitalWrite(PIN_008,HIGH);
  displayPrepare();
  digitalWrite(PIN_008,LOW);
  if (runs % 2) {  // draw little alternating marker on each update
    display.drawRect(5, 5, 4, 4, GxEPD_BLACK);
  } else {
    display.fillRect(5, 5, 4, 4, GxEPD_BLACK);
  }
  drawTempAtDot(DISP_TEMP_X, DISP_TEMP_Y);
  drawHum(DISP_HUM_X, DISP_HUM_Y);
  drawCO2(DISP_CO2_X, DISP_CO2_Y);
  drawBattery(DISP_BAT_X, DISP_BAT_Y);
  drawGraph(DISP_GRAPH_X, DISP_GRAPH_Y, DISP_HEIGHT);
  drawFace(DISP_FACE_CENTER_X, DISP_FACE_CENTER_Y, DISP_FACE_RADIUS);
  digitalWrite(PIN_008,HIGH);
  if (runs % 16) {
    display.display(true);  // partial update
  } else {
    display.display(false);  // full update
  }
  displayDisable();
  runs++;
  digitalWrite(PIN_008,LOW);
}

void doAdvertising() {
  
  //static uint8_t packetID=0;                            //uncomment
  //packetID++;                                           //for
  //bthome.addMeasurement(ID_PACKET, packetID);//3        //debugging
  bthome.addMeasurement(ID_TEMPERATURE_PRECISE, temp);//3
  bthome.addMeasurement(ID_HUMIDITY, hum);//2
  bthome.addMeasurement(ID_CO2, co2);//3
  bthome.addMeasurement(ID_VOLTAGE,Vbat);//3
  bthome.addMeasurement(ID_BATTERY,(uint8_t)batteryPercent);//2
  bthome.addMeasurement_state(STATE_BATTERY_LOW,(batLevel==0 ? 1 : 0));//2
  bthome.sendPacket(500);

}

float readVbat() {
  static double prevRslt=5.0;
  analogReference(AR_INTERNAL_1_2);
  analogReadResolution(12);
  analogOversampling(64);
  double adcRslt = analogRead(VBAT_PIN);
  double newRslt = adcRslt * 1.2 /*reference 0.6V*2*/ * 4.0 /*resistor divider ratio*/ * V_BAT_CALIBRATION_FACTOR /*calibration factor*/ / 4096.0 /*12bit resolution*/;
  //ADC on rf54840 is very noisy. To avoid voltage graph jitter in HA we only return chabged value if it's lower than previously measured.
  //To sefely detect that battery is being charged, we update voltage only if it icreased by more than 0.02V compared to previous measurement
    
  if (newRslt - prevRslt > 0.02) {//seems to be charging
    prevRslt=newRslt;
  } else {
    prevRslt=min(prevRslt,newRslt);
  }
  return prevRslt;
}

void powerOff() {
  displayPrepare();
  display.display(false); //show empty screen
  digitalWrite(MOSFET_PIN,LOW); //cutoff power
  //following lines try to reduce as much power as possible in case the cutoff switch is absent
  //total current draw will still be around 100 uA slowly draining the battery
  displayDisable();
  digitalWrite(PIN_013,LOW); //disable onboard 3.3V LDO regulator
  NRF_POWER->SYSTEMOFF=1; //power off the mcu 
}

// void tst() {
//     digitalWrite(PIN_100,LOW);
//     for (int i=0;i<3;i++) {
//     digitalWrite(PIN_100,HIGH);
//     delay(100);
//     digitalWrite(PIN_100,LOW);
//     delay(100);
//   }
// }

void setup()
{
 
  NRF_COMP->ENABLE = 0; //save 30 microamps during sleep

  pinMode(PIN_013,OUTPUT); //onboard LDO EN pin
  digitalWrite(PIN_013,HIGH); //enable onboard 3.3V LDO regulator for powering sensor and display

  display.init();
  u8g2.begin(display);

  Wire.setPins(MY_SDA_PIN,MY_SCL_PIN);
  Wire.begin();
  mySensor.begin(false,false,false);
  mySensor.setSensorAltitude(SCD4x_ALTITUDE);
  mySensor.setTemperatureOffset(SCD4x_TEMP_OFFSET);
  
  bthome.begin(DEVICE_NAME, false, "", false);

  pinMode(VBAT_PIN, INPUT);
  pinMode(MOSFET_PIN,OUTPUT);
  digitalWrite(MOSFET_PIN,HIGH); //VDDH MOSFET switch, must be kept high to power the board and MCU
  //for this to work the board should be modified according to instructions
  //and a power switch circuit added

  pinMode(BUTTON_PIN,INPUT_PULLDOWN);

  //full update display to indicate powering on
  batLevel=4; //never show low battery at power-on
  updateDisplay();
}

bool buttonLongPressed() {
  static uint32_t lastMillis;
  static bool prevState=false;
  bool pressed=digitalRead(BUTTON_PIN);
  if (pressed) {
    if (prevState) {
      if (millis()-lastMillis > 3500) {
        prevState=false; //reset
        return true;
      }
    } else {
      lastMillis=millis();
    }
  }
  prevState=pressed;
  return false;
}
  

int getBatteryPercent(double voltage) {
  //Followig formula is the result of curve fitting based on actual discharge history over 2.5 months.
  //3.0 volts and below return 0 percent, 4.19 volts and above return 100 percent.
  //Formula works for my 2500mAh LiPo cell. Other cells might have different discharge curves.
  //This great tool was used to produce the formula: https://www.standardsapplied.com/curvefit-pro.html
  return constrain(-11.683*pow(voltage,3)+163.38*pow(voltage,2)-633.218*voltage+745.416,0,100);
}

void loop() {
  static uint32_t lastMillis=0;

  Vbat = readVbat();

  batteryPercent = getBatteryPercent(Vbat);
  if (batteryPercent > 75) {
    batLevel = 4;
  } else if (batteryPercent > 50) {
    batLevel = 3;
  } else if (batteryPercent > 25) {
    batLevel = 2;
  } else if (batteryPercent > 4) {
    batLevel = 1;
  } else {
    batLevel = 0;
  }
  
  executeMeasurementCycle();

  doAdvertising();
  
  if (batteryPercent==0) {
    powerOff();
  }
  
  updateDisplay();

  while ((millis()-lastMillis) < MEASUREMENT_PERIOD*1000) {
    if (buttonLongPressed()) {
      co2Calibrate();
      lastMillis=millis()-MEASUREMENT_PERIOD*1000; //do as if only exactly one period had passed
    }
    delay(2000);
  }
  lastMillis += MEASUREMENT_PERIOD*1000;
  
}
