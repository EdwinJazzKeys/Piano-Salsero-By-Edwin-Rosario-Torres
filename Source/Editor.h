#pragma once
static const Colour cyan(0xff22e6ff),purple(0xff9b6bff),silver(0xffc7cdd6),panel(0xff15171d),black(0xff07080b);
struct Look:LookAndFeel_V4{
 Look(){setColour(TextButton::buttonColourId,panel);setColour(ComboBox::backgroundColourId,panel);
  setColour(Slider::textBoxOutlineColourId,Colours::transparentBlack);setColour(TextButton::buttonOnColourId,purple);}
 void drawRotarySlider(Graphics&g,int x,int y,int w,int h,float p,float a,float b,Slider&)override{
  auto r=Rectangle<int>(x,y,w,h).toFloat();auto c=r.getCentre();float rad=jmin(r.getWidth(),r.getHeight())/2-6,an=a+p*(b-a);
  Path track,val;track.addCentredArc(c.x,c.y,rad,rad,0,a,b,true);val.addCentredArc(c.x,c.y,rad,rad,0,a,an,true);
  g.setColour(panel.brighter(0.2f));g.strokePath(track,PathStrokeType(5));
  g.setGradientFill(ColourGradient(purple,r.getX(),r.getBottom(),cyan,r.getRight(),r.getY(),false));g.strokePath(val,PathStrokeType(5));
  g.setGradientFill(ColourGradient(silver,c.x,c.y-rad,black,c.x,c.y+rad,false));g.fillEllipse(c.x-rad+9,c.y-rad+9,2*rad-18,2*rad-18);
  g.setColour(Colours::white);g.drawLine({c.getPointOnCircumference(rad*0.3f,an),c.getPointOnCircumference(rad-11,an)},3);}
};
struct Editor:AudioProcessorEditor,Timer{
 Proc&p;Look look;Slider knob[7];std::unique_ptr<APVTS::SliderAttachment> att[7];
 TextButton bypass{"BYPASS"},undo{"UNDO"},redo{"REDO"},save{"SAVE"},load{"LOAD"};
 std::unique_ptr<APVTS::ButtonAttachment> bypassAtt;ComboBox preset;std::unique_ptr<FileChooser> chooser;
 float hin[240]{},hout[240]{},mIn=0,mOut=0,mRed=0,phase=0;int head=0;
 Editor(Proc&x):AudioProcessorEditor(x),p(x){
  setLookAndFeel(&look);setSize(900,600);
  for(int i=0;i<7;++i){auto&k=knob[i];k.setSliderStyle(Slider::RotaryHorizontalVerticalDrag);
   k.setTextBoxStyle(Slider::TextBoxBelow,false,70,18);addAndMakeVisible(k);
   att[i]=std::make_unique<APVTS::SliderAttachment>(p.apvts,ids[i],k);
   k.onDragStart=[this]{p.undo.beginNewTransaction();};
   k.setBounds(i==0?Rectangle<int>(345,70,210,230):Rectangle<int>(24+(i-1)*143,436,135,135));}
  for(int i=0;i<8;++i)preset.addItem(presets[i].name,i+1);
  preset.setSelectedId(p.program+1,dontSendNotification);preset.onChange=[this]{p.setCurrentProgram(preset.getSelectedId()-1);};
  addAndMakeVisible(preset);preset.setBounds(330,16,240,28);
  Button* bs[]={&undo,&redo,&save,&load,&bypass};int bx[]={586,650,714,778,800};
  for(int i=0;i<5;++i){addAndMakeVisible(bs[i]);bs[i]->setBounds(bx[i],16,58,28);}
  bypass.setBounds(790,58,86,28);bypass.setClickingTogglesState(true);
  bypassAtt=std::make_unique<APVTS::ButtonAttachment>(p.apvts,"bypass",bypass);
  undo.onClick=[this]{p.undo.undo();};redo.onClick=[this]{p.undo.redo();};
  save.onClick=[this]{pick(true);};load.onClick=[this]{pick(false);};
  startTimerHz(30);
 }
 ~Editor()override{setLookAndFeel(nullptr);}
 void pick(bool saving){
  chooser=std::make_unique<FileChooser>(saving?"Save preset":"Load preset",File::getSpecialLocation(File::userDocumentsDirectory),"*.purity");
  chooser->launchAsync(FileBrowserComponent::canSelectFiles|(saving?FileBrowserComponent::saveMode:FileBrowserComponent::openMode),
   [this,saving](const FileChooser&fc){auto f=fc.getResult();if(f==File())return;
    if(saving){if(auto x=p.apvts.copyState().createXml())x->writeTo(f.withFileExtension("purity"));}
    else if(auto x=parseXML(f))if(x->hasTagName("state"))p.apvts.replaceState(ValueTree::fromXml(*x));});
 }
 void timerCallback()override{
  hin[head]=p.inPk;hout[head]=p.outPk;head=(head+1)%240;
  mIn=jmax(p.inPk.load(),mIn*0.85f);mOut=jmax(p.outPk.load(),mOut*0.85f);
  mRed+=(p.reduction.load()-mRed)*0.25f;phase+=0.08f;repaint();
 }
 void meter(Graphics&g,int x,float amount,const String&label){
  g.setColour(panel);g.fillRoundedRectangle((float)x,70,16,200,4);
  const float h=200*jlimit(0.f,1.f,amount);
  g.setGradientFill(ColourGradient(cyan,0,270,purple,0,70,false));g.fillRoundedRectangle((float)x,270-h,16,h,4);
  g.setColour(silver);g.setFont(11);g.drawText(label,x-17,274,50,14,Justification::centred);
 }
 void wave(Graphics&g,Rectangle<int>r,const float*h,Colour c,const String&label){
  g.setColour(panel);g.fillRoundedRectangle(r.toFloat(),6);g.setColour(c);
  for(int i=0;i<240;++i){const float a=jmin(1.f,std::sqrt(h[(head+i)%240]))*(r.getHeight()/2-3);
   const float x=r.getX()+i*r.getWidth()/240.f;g.drawVerticalLine((int)x,r.getCentreY()-a,r.getCentreY()+a+1);}
  g.setColour(silver);g.drawText(label,r.reduced(8,4),Justification::topLeft);
 }
 void paint(Graphics&g)override{
  g.fillAll(black);g.setColour(Colours::white);g.setFont(FontOptions(22,Font::bold));g.drawText("AI VOCAL PURITY",24,16,290,28,Justification::left);
  g.setFont(11);g.setColour(cyan);g.drawText("Clean Your Vocals Instantly with AI-Powered Purity",24,44,300,16,Justification::left);
  const float glow=jlimit(0.f,1.f,mRed/24),r=112+glow*16+std::sin(phase)*3;
  g.setGradientFill(ColourGradient(purple.withAlpha(0.25f+glow*0.6f),450,175,Colours::transparentBlack,450+r+20,175,true));
  g.fillEllipse(450-r-20,175-r-20,2*r+40,2*r+40);
  auto db=[](float v){return (Decibels::gainToDecibels(v)+60)/60;};
  meter(g,60,db(mIn),"IN");meter(g,820,db(mOut),"OUT");meter(g,110,mRed/30,"NR");
  g.setColour(silver);g.setFont(13);
  g.drawText(p.apvts.getRawParameterValue("bypass")->load()>0.5f?"BYPASSED":mRed>1?"AI ACTIVE: removing noise "+String(mRed,1)+" dB":"AI READY",250,300,400,18,Justification::centred);
  g.drawText(p.vad.load()>0.5f?"VOICE DETECTED":"no voice",250,318,400,16,Justification::centred);
  g.setColour(Colours::white);g.drawText(names[0],345,56,210,16,Justification::centred);
  for(int i=1;i<7;++i)g.drawText(names[i],24+(i-1)*143,418,135,16,Justification::centred);
  wave(g,{24,342,420,68},hin,silver,"INPUT");wave(g,{456,342,420,68},hout,cyan,"PROCESSED");
 }
};
