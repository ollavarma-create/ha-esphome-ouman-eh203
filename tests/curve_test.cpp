#include "../components/ouman_eh203/heating_curve.h"
#include "../components/ouman_eh203/protocol.h"
#include <cassert>
#include <cstring>
#include <initializer_list>
using namespace esphome::ouman_eh203;
int main() {
  HeatingCurve c;
  uint8_t data[31]{0,38,34,25,22,20,244,0,10};
  assert(decode_curve(data,c) && c.count==5 && c.x[1]==-12);
  assert(std::fabs(curve_temperature(c,-4.1f)-28.075f)<0.001f);
  assert(curve_temperature(c,-30)==38 && curve_temperature(c,30)==20);
  assert(std::isnan(curve_temperature(c,NAN)));
  char buf[128]; curve_json(c,buf);
  assert(std::strcmp(buf,"{\"mode\":5,\"provisional\":false,\"points\":[[-20,38],[-12,34],[0,25],[10,22],[20,20]]}")==0);
  data[0]=1; data[7]=254;
  assert(decode_curve(data,c) && c.count==3 && c.x[1]==0 && c.y[1]==25);
  assert(curve_temperature(c,0)==25);
  data[0]=0; data[6]=0; data[7]=0;
  assert(!decode_curve(data,c) && std::isnan(curve_temperature(c,0)));
  curve_json(c,buf); assert(std::strcmp(buf,"{\"available\":false}")==0);
  uint8_t legacy[31]{62,42,20};
  assert(decode_curve(legacy,c,true) && c.provisional && c.count==3);
  assert(curve_temperature(c,-10)==52);
  legacy[0]=0; assert(!decode_curve(legacy,c,true));
  for (uint8_t id : {65,66}) {
    uint8_t request[6]{};
    assert(make_read_request(id,request) && request[1]==0x81);
    TemperatureParser parser; parser.begin(id);
    uint8_t frame[37]{2,6,33,0,id};
    for(size_t i=0;i<31;++i) frame[i+5]=data[i];
    for(size_t i=1;i<36;++i) frame[36]+=frame[i];
    float v=999; Result r=Result::NONE;
    for(auto b:frame) r=parser.feed(b,v);
    assert(r==Result::VALID && v==999);
    ++frame[36]; for(auto b:frame) r=parser.feed(b,v);
    assert(r==Result::INVALID);
  }
  assert(poll_id(L1_CURVE_SLOT)==65 && poll_id(L2_CURVE_SLOT)==66);
}
