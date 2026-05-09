//use this file to set up display driver and sizes/positions of screen elements
//you can make several files if you have several devices with differet displays
//then include needed file in main.cpp before compiling

//==== GxEPD display setup. Look at example files in GxEPD library example folder for hints how to setup this
#include <GxEPD2_BW.h>
#define GxEPD2_DISPLAY_CLASS GxEPD2_BW
#define GxEPD2_DRIVER_CLASS GxEPD2_213_GDEY0213B74 // GDEY0213B74 122x250, SSD1680, (FPC-A002 20.04.08)
#define MAX_DISPLAY_BUFFER_SIZE 16387ul
#define MAX_HEIGHT(EPD) (EPD::HEIGHT <= MAX_DISPLAY_BUFFER_SIZE / (EPD::WIDTH / 8) ? EPD::HEIGHT : MAX_DISPLAY_BUFFER_SIZE / (EPD::WIDTH / 8))
GxEPD2_DISPLAY_CLASS<GxEPD2_DRIVER_CLASS, MAX_HEIGHT(GxEPD2_DRIVER_CLASS)> display(GxEPD2_DRIVER_CLASS(/*CS=*/ PIN_010, /*DC=*/ PIN_029, /*RST=*/ PIN_002, /*BUSY=*/ PIN_009));

//font and size selection
#define DISP_TEMP_FONT u8g2_font_logisoso28_tn //temperature and humidity font
#define DISP_CO2_FONT u8g2_font_logisoso38_tn //co2 font

//variours coordinates and sizes to draw screen elements
#define DISP_TEMP_X 162
#define DISP_TEMP_Y 35
#define DISP_HUM_X 238
#define DISP_HUM_Y 35
#define DISP_CO2_X 223
#define DISP_CO2_Y 79
#define DISP_BAT_X 225
#define DISP_BAT_Y 70
#define DISP_GRAPH_X 130
#define DISP_GRAPH_Y 125
#define DISP_HEIGHT 36
#define DISP_FACE_CENTER_X 60
#define DISP_FACE_CENTER_Y 67
#define DISP_FACE_RADIUS 59
