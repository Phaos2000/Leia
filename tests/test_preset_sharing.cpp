#include <cstdio>
#include <chrono>
#include <filesystem>
#include "ChordPresets.h"
using namespace chordsgui;
static unsigned failures=0, checks=0;
#define CHECK(x) do { ++checks; if (!(x)) { ++failures; printf("FAIL %d: %s\n",__LINE__,#x); } } while(0)
int main(int argc,char** argv){
 ChordRouter r; applyAppDefaults(r); PresetReadReport q;
 const auto initial=saveIni(r);
 CHECK(applyPresetText("leia-preset=1\nscale=dorian\nchord=Maj7\n",r,&q)==0);
 CHECK(q.understood==2 && !q.newer && q.firstError.empty());
 CHECK(r.engine.chordType()==ChordType::Major7);
 CHECK(applyPresetText("\xEF\xBB\xBF" "leia-preset=2\nscale=minor\nunrecognized=x\n",r,&q)==1);
 CHECK(q.newer && q.understood==1 && q.firstError.find("Line 3:")==0);
 const auto before=saveIni(r);
 CHECK(applyPresetText("\xFF\xFE",r,&q)==1 && !q.fatal.empty() && saveIni(r)==before);
 CHECK(applyPresetText(std::string(65537,65),r,&q)==1 && saveIni(r)==before);
 CHECK(applyPresetText("leia-preset=0\nscale=major\n",r,&q)==1 && saveIni(r)==before);
 CHECK(applyPresetText("leia-preset=1\nleia-preset=2\n",r,&q)==1 && saveIni(r)==before);
 const auto input=r.inputPort, output=r.outputPort; const auto bypass=r.bypass;
 CHECK(applyPresetText("input=bad\noutput=bad\nbypass=on\nscale=major\n",r,&q)==0);
 CHECK(r.inputPort==input && r.outputPort==output && r.bypass==bypass);
 const bool ownFolder=argc<2;
 std::filesystem::path testFolder;
 if(ownFolder){
  const auto stamp=std::chrono::steady_clock::now().time_since_epoch().count();
  const auto base=std::filesystem::temp_directory_path();
  for(unsigned i=0;i<100;++i){
   const auto candidate=base/("leia-preset-test-"+std::to_string(stamp)+"-"+std::to_string(i));
   if(std::filesystem::create_directory(candidate)){testFolder=candidate;break;}
  }
  if(testFolder.empty()){printf("Cannot create isolated preset test directory\n");return 1;}
 }else testFolder=std::filesystem::u8path(argv[1]);
 const std::string folder=testFolder.u8string(); std::string data,error;
 CHECK(savePreset(folder,"Versioned",versionedPresetText(r)));
 CHECK(loadPresetFile(folder,"Versioned",data,&error) && data.find("leia-preset=1\n")==0);
 CHECK(savePreset(folder,"Legacy",presetText(r)));
 CHECK(loadPresetFile(folder,"Legacy",data,&error) && applyPresetText(data,r,&q)==0);
 CHECK(savePreset(folder,"Oversize",std::string(65537,65)));
 CHECK(!loadPresetFile(folder,"Oversize",data,&error) && !error.empty());
 CHECK(savePreset(folder,"UTF16","\xFF\xFE"));
 CHECK(!loadPresetFile(folder,"UTF16",data,&error) && !error.empty());
 for(const auto& p:kBuiltinPresets)for(unsigned tonic=0;tonic<12;++tonic){
  ChordRouter a; applyAppDefaults(a); a.map.setTonic(static_cast<uint8_t>(tonic));
  CHECK(applyPresetText(p.text,a,&q)==0 && !q.newer && q.fatal.empty());
  const auto expected=saveIni(a);
  CHECK(applyPresetText(versionedPresetText(a),a,&q)==0 && saveIni(a)==expected);
 }
 // Every built-in, both enabled and disabled performance switches, non-default keyboard and strum settings.
 for(const auto& p:kBuiltinPresets)for(bool enabled:{false,true}){
  ChordRouter a; applyAppDefaults(a);
  a.layout=static_cast<KeyLayout>(1); a.snap=a.bassNote=a.latch=a.humanize=a.strum=enabled;
  a.strumDir=StrumDirection::Alternate; a.strumLength=StrumLength::OneStep; a.strumRate=0; a.strumMs=20; a.syncTempo=enabled;
  CHECK(applyBrowsingPresetText(p.text,a,&q)==0);
  CHECK(a.layout==static_cast<KeyLayout>(1) && a.snap==enabled && a.bassNote==enabled && a.latch==enabled && a.humanize==enabled && a.strum==enabled);
  CHECK(a.strumDir==StrumDirection::Alternate && a.strumLength==StrumLength::OneStep && a.strumRate==0 && a.strumMs==20 && a.syncTempo==enabled);
 }
 CHECK(validateSharedPreset(sharedPresetText(r,"Test name",false),q));
 CHECK(sharedPresetName(sharedPresetText(r,"Test name",true))=="Test name");
 CHECK(!validateSharedPreset("",q));
 CHECK(!validateSharedPreset("chordnames=2\n",q));
 CHECK(!validateSharedPreset("input=bad\n",q));
 CHECK(!validateSharedPreset("scale=unknown\n",q));
 CHECK(!validateSharedPreset("scale=major\n# \xC0\xAF\n",q));
 CHECK(validateSharedPreset("leia-preset=2\nscale=major\nfuture-option=on\n",q) && q.newer && q.bad==1);
 CHECK(importedPresetName("Song",{"song","SONG (2)"})=="Song (3)");
 CHECK(importedPresetName("CON",{})=="Imported preset");
 CHECK(importedPresetName(std::string(32,65),{std::string(32,65)}).size()==32);
 CHECK(importedPresetName(kBuiltinPresets[0].name,{})!=kBuiltinPresets[0].name);
 {
  ScaleMode scale; uint8_t tonic = 255;
  for(const char* word:{"aeolian","natural-minor","natural minor","AEOLIAN"}) CHECK(tryParseScale(word,scale) && scale==ScaleMode::NaturalMinor);
  const char* names[]={"c","c#","d","eb","e","f","f#","g","ab","a","bb","b"};
  for(unsigned i=0;i<12;++i) CHECK(tryParseTonic(names[i],tonic) && tonic==i);
  CHECK(!tryParseTonic("invalid",tonic));
  CHECK(applyPresetText("scale=aeolian\ntonic=eb\n",r,&q)==0 && r.map.settings().tonic==3 && r.map.settings().scale==ScaleMode::NaturalMinor);
 }
 if(ownFolder){std::error_code ec; std::filesystem::remove_all(testFolder,ec); CHECK(!ec);}
 printf("Preset sharing: %u checks, %u failures\n",checks,failures); return failures?1:0;
}
