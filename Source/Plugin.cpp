#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_dsp/juce_dsp.h>
#include "Denoiser.h"
using namespace juce;
using APVTS=AudioProcessorValueTreeState;
static const char* ids[7]={"clean","strength","presence","detail","ambience","output","mix"};
static const char* names[7]={"AI CLEAN","STRENGTH","VOICE PRESENCE","DETAIL","AMBIENCE","OUTPUT","MIX"};
struct Preset{const char* name;float v[7];};
static const Preset presets[8]={
 {"Clean Studio Vocal",{80,20,25,50,10,0,100}},{"Podcast Voice",{90,40,35,30,5,0,100}},
 {"Female Vocal",{80,25,30,65,10,0,100}},{"Male Vocal",{80,25,20,45,10,0,100}},
 {"Streaming Voice",{90,50,40,35,5,0,100}},{"Noisy Room",{100,60,35,30,0,0,100}},
 {"Maximum Noise Removal",{100,100,30,15,0,0,100}},{"Natural Vocal",{60,10,10,60,30,0,100}}};
static APVTS::ParameterLayout layout(){
 APVTS::ParameterLayout l;
 for(int i=0;i<7;++i)l.add(std::make_unique<AudioParameterFloat>(ParameterID{ids[i],1},names[i],
   i==5?NormalisableRange<float>(-24,12,0.1f):NormalisableRange<float>(0,100,1),presets[0].v[i]));
 l.add(std::make_unique<AudioParameterBool>(ParameterID{"bypass",1},"BYPASS",false));
 return l;
}
struct Proc:AudioProcessor{
 UndoManager undo; APVTS apvts{*this,&undo,"state",layout()};
 Denoiser dn[2]; AudioBuffer<float> wet,dry; int program=0;
 dsp::ProcessorDuplicator<dsp::IIR::Filter<float>,dsp::IIR::Coefficients<float>> eq;
 SmoothedValue<float> gain,mix,byp;
 std::atomic<float> inPk{0},outPk{0},reduction{0},vad{0};
 Proc():AudioProcessor(BusesProperties().withInput("In",AudioChannelSet::stereo(),true).withOutput("Out",AudioChannelSet::stereo(),true)){}
 bool isBusesLayoutSupported(const BusesLayout&l)const override{auto o=l.getMainOutputChannelSet();
  return o==l.getMainInputChannelSet()&&(o==AudioChannelSet::mono()||o==AudioChannelSet::stereo());}
 float v(const char* id)const{return apvts.getRawParameterValue(id)->load();}
 void prepareToPlay(double sr,int)override{
  for(auto&d:dn)d.prepare(sr);
  wet.setSize(2,4096);dry.setSize(2,4096);
  *eq.state=dsp::IIR::ArrayCoefficients<float>::makePeakFilter(sr,3500,0.8f,1);
  eq.prepare({sr,4096,(uint32)getTotalNumOutputChannels()});
  for(auto*s:{&gain,&mix,&byp})s->reset(sr,0.03);
  setLatencySamples(dn[0].totalLatency());
 }
 void releaseResources()override{}
 void processBlock(AudioBuffer<float>&b,MidiBuffer&)override{
  ScopedNoDenormals nd;const int ch=jmin(2,getTotalNumInputChannels());
  Denoiser::Settings s{v("clean")/100,v("strength")/100,v("detail")/100,v("ambience")/100};
  float pi=0,po=0,pr=0;
  for(int off=0;off<b.getNumSamples();off+=4096){
   const int n=jmin(4096,b.getNumSamples()-off);
   pi=jmax(pi,b.getMagnitude(off,n));
   for(int c=0;c<ch;++c)dn[c].process(b.getReadPointer(c,off),wet.getWritePointer(c),dry.getWritePointer(c),n,s);
   const float dryRms=dry.getRMSLevel(0,0,n),wetRms=wet.getRMSLevel(0,0,n);
   pr=jmax(0.f,Decibels::gainToDecibels(dryRms)-Decibels::gainToDecibels(wetRms));
   *eq.state=dsp::IIR::ArrayCoefficients<float>::makePeakFilter(getSampleRate(),3500,0.8f,Decibels::decibelsToGain(v("presence")*0.06f));
   dsp::AudioBlock<float> blk(wet.getArrayOfWritePointers(),(size_t)ch,(size_t)n);
   eq.process(dsp::ProcessContextReplacing<float>(blk));
   gain.setTargetValue(Decibels::decibelsToGain(v("output")));mix.setTargetValue(v("mix")/100);byp.setTargetValue(v("bypass"));
   for(int i=0;i<n;++i){const float g=gain.getNextValue(),m=mix.getNextValue(),bp=byp.getNextValue();
    for(int c=0;c<ch;++c){const float d=dry.getSample(c,i),p=(d+(wet.getSample(c,i)-d)*m)*g;
     b.setSample(c,off+i,p+(d-p)*bp);}}
   po=jmax(po,b.getMagnitude(off,n));
  }
  inPk=pi;outPk=po;reduction=v("bypass")>0.5f?0:pr;vad=dn[0].voice();
 }
 int getNumPrograms()override{return 8;} int getCurrentProgram()override{return program;}
 void setCurrentProgram(int i)override{program=jlimit(0,7,i);undo.beginNewTransaction();
  for(int k=0;k<7;++k){auto*p=apvts.getParameter(ids[k]);p->setValueNotifyingHost(p->convertTo0to1(presets[program].v[k]));}}
 const String getProgramName(int i)override{return presets[jlimit(0,7,i)].name;}
 void changeProgramName(int,const String&)override{}
 void getStateInformation(MemoryBlock&d)override{if(auto x=apvts.copyState().createXml())copyXmlToBinary(*x,d);}
 void setStateInformation(const void*d,int n)override{if(auto x=getXmlFromBinary(d,n))apvts.replaceState(ValueTree::fromXml(*x));}
 AudioProcessorEditor* createEditor()override;
 bool hasEditor()const override{return true;}
 const String getName()const override{return "AI Vocal Purity";}
 bool acceptsMidi()const override{return false;} bool producesMidi()const override{return false;}
 double getTailLengthSeconds()const override{return 0.1;}
};
#include "Editor.h"
AudioProcessorEditor* Proc::createEditor(){return new Editor(*this);}
AudioProcessor* JUCE_CALLTYPE createPluginFilter(){return new Proc();}
