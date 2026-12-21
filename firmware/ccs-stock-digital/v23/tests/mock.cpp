#include <stdint.h>
#define HOST_TEST
enum {LOW=0,HIGH=1,OUTPUT=1,INPUT=0,INPUT_PULLUP=2,A0=14,A2=16,A3=17};
int pins[32],beam,servoPos;
uint32_t clockMs;
void digitalWrite(int p,int v){pins[p]=v;}
int digitalRead(int p){return pins[p];}
int analogRead(int){return beam;}
void analogReadResolution(int){}
void pinMode(int,int){}
uint32_t millis(){return clockMs;}
bool fail;
struct Servo{
 int attach(int,int,int){return !fail;}
 void write(int a){servoPos=a;}
 bool attached(){return true;}
 void detach(){}
};
struct Device{
 Device(int=0,int=0,Device* =nullptr,int=0){}
 template<class T> void print(T){}
 template<class T> void println(T){}
 int read(){return 0;} int available(){return 0;}
 bool begin(int=0,int=0){return false;}
 void setWireTimeout(int,bool){} void setTextWrap(bool){}
 void setTextColor(int){} void setCursor(int,int){} void setTextSize(int){}
 void fillRect(int,int,int,int,int){} void drawRect(int,int,int,int,int){}
 void clearDisplay(){} void display(){}
} Wire,Serial;
using Adafruit_SH1106G=Device;
#include "../CCS_V23/CCS_V23.ino"
extern "C" void initTest(int fault){fail=fault;setup();}
extern "C" void tick(uint32_t now,int keys,int stock,int raw,int* out){
 clockMs=now; pins[7]=!(keys&1); pins[8]=!(keys&2); pins[14]=stock; beam=raw;
 loop();
 int data[]={stage,result,servoPos,pins[10],pins[11],pins[12],recovery,clearVerified,shown,pinCheck,lastLow,(int)lowEvents,releasedMask,failedAt,countSamples,secondWindow};
 for(int i=0;i<16;i++)out[i]=data[i];
}
