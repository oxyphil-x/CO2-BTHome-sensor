//use this file to set up display driver and sizes/positions of screen elements
//you can make several files if you have several devices with differet displays
//then include needed file in main.cpp before compiling

//==== GxEPD display setup. Look at example files in GxEPD library example folder for hints how to setup this
#include <GxEPD2_BW.h>
#define GxEPD2_DISPLAY_CLASS GxEPD2_BW
#define GxEPD2_DRIVER_CLASS GxEPD2_213_T5D // GDEW0213T5D 104x212, UC8151D, (WFT0213CZ16)
#define MAX_DISPLAY_BUFFER_SIZE 16387ul
#define MAX_HEIGHT(EPD) (EPD::HEIGHT <= MAX_DISPLAY_BUFFER_SIZE / (EPD::WIDTH / 8) ? EPD::HEIGHT : MAX_DISPLAY_BUFFER_SIZE / (EPD::WIDTH / 8))
GxEPD2_DISPLAY_CLASS<GxEPD2_DRIVER_CLASS, MAX_HEIGHT(GxEPD2_DRIVER_CLASS)> display(GxEPD2_DRIVER_CLASS(/*CS=*/ PIN_010, /*DC=*/ PIN_029, /*RST=*/ PIN_002, /*BUSY=*/ PIN_009));

//font and size selection
#define DISP_TEMP_FONT u8g2_font_logisoso24_tn //temperature and humidity font
#define DISP_CO2_FONT u8g2_font_logisoso32_tn //co2 font

//variours coordinates and sizes to draw screen elements
#define DISP_TEMP_X 135
#define DISP_TEMP_Y 27
#define DISP_HUM_X 200
#define DISP_HUM_Y 27
#define DISP_CO2_X 184
#define DISP_CO2_Y 63
#define DISP_BAT_X 186
#define DISP_BAT_Y 54
#define DISP_GRAPH_X 110
#define DISP_GRAPH_Y 100
#define DISP_HEIGHT 28
#define DISP_FACE_CENTER_X 52
#define DISP_FACE_CENTER_Y 52
#define DISP_FACE_RADIUS 48
