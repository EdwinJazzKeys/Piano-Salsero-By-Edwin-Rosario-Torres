#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <rnnoise.h>
#include <vector>
// One channel: host rate -> 48 kHz -> neural net -> host rate, with a time-aligned dry path.
class Denoiser {
public:
 struct Settings { float clean, strength, detail, ambience; };
 ~Denoiser(){ if(st) rnnoise_destroy(st); }
 static int latencyFor(double sr){ return (int)std::ceil(488*sr/48000.0)+32; }
 int totalLatency()const{ return latency+(int)std::lround(480*sr/48000.0)+2+(int)std::lround(2*sr/48000.0); }
 void prepare(double rate){
  sr=rate; latency=latencyFor(sr);
  if(st) rnnoise_destroy(st);
  st=rnnoise_create(nullptr);
  for(auto* q:{&in,&net,&out,&dryQ}){ q->clear(); q->reserve(1<<17); }
  out.assign((size_t)latency,0.f); dryQ.assign((size_t)totalLatency(),0.f);
  down.reset(); up.reset(); std::fill(std::begin(prev),std::end(prev),0.f);
  gate=1; vad=0; lp=0;
 }
 // n <= 4096. wet receives the processed signal, dry the delayed original.
 void process(const float* x,float* wet,float* dry,int n,const Settings& s){
  in.insert(in.end(),x,x+n); dryQ.insert(dryQ.end(),x,x+n);
  const double toNet=sr/48000.0, toHost=48000.0/sr;
  while((double)in.size()>=480*toNet+8){
   float frame[480],clean[480];
   const int used=down.process(toNet,in.data(),frame,480);
   in.erase(in.begin(),in.begin()+used);
   for(float& v:frame) v*=32768.f;            // RNNoise expects 16-bit range
   vad=rnnoise_process_frame(st,clean,frame);
   const float target=1.f-s.strength*0.9f*(1.f-vad);
   const float keep=1.f-s.clean*(1.f-s.ambience);
   const float a=1.f-std::exp(-1.f/(0.19f*48000.f)); // gate release coefficient
   for(int i=0;i<480;++i){
    gate+=(target-gate)*(target>gate?0.01f:a*4.f);
    const float original=prev[i]/32768.f, den=clean[i]/32768.f, removed=original-den;
    lp+=0.4f*(removed-lp);                    // split off the highs for DETAIL
    net.push_back(den*gate+removed*keep*gate+(removed-lp)*s.detail*vad*0.5f*(1.f-keep));
    prev[i]=frame[i];
   }
  }
  const int m=(int)(((double)net.size()-8)/toHost);
  if(m>0){
   const size_t old=out.size(); out.resize(old+(size_t)m);
   const int used=up.process(toHost,net.data(),out.data()+old,m);
   net.erase(net.begin(),net.begin()+used);
  }
  pop(out,wet,n); pop(dryQ,dry,n);
 }
 float voice()const{ return vad; }
private:
 static void pop(std::vector<float>& q,float* d,int n){
  const int k=juce::jmin(n,(int)q.size());
  std::copy(q.begin(),q.begin()+k,d); std::fill(d+k,d+n,0.f); q.erase(q.begin(),q.begin()+k);
 }
 DenoiseState* st=nullptr; double sr=48000; int latency=520;
 std::vector<float> in,net,out,dryQ; float prev[480]{},gate=1,vad=0,lp=0;
 juce::LagrangeInterpolator down,up;
};
