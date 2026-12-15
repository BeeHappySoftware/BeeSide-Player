#pragma once
#include "PodcastLibrary.h"
#include <map>
#include <sstream>
#include <cmath>
#include <ctime>
#include <iomanip>
namespace Podcasts {
struct Listening { double position=0, duration=0; bool completed=false; long long updated=0; };
using History=std::map<std::string,Listening>;
inline History ParseHistory(const std::string& text) {
 History result; std::istringstream lines(text); std::string line;
 while(std::getline(lines,line)){std::istringstream in(line); std::string key; Listening p; int done;
  if(in>>key>>p.position>>p.duration>>done>>p.updated && key.size()==16 && key.find_first_not_of("0123456789abcdef")==std::string::npos && std::isfinite(p.position)&&std::isfinite(p.duration)&&p.position>=0&&p.duration>=0&&(done==0||done==1)){p.completed=done;result[key]=p;}}
 return result;
}
inline std::string SerializeHistory(const History& history){std::ostringstream out;out<<std::setprecision(15);for(const auto& pair:history){const auto& p=pair.second;out<<pair.first<<' '<<p.position<<' '<<p.duration<<' '<<p.completed<<' '<<p.updated<<'\n';}return out.str();}
inline bool InProgress(const Listening& p){return !p.completed && p.position>0;}
inline double ResumePosition(const Listening& p,double duration){return !p.completed && p.position>0 && (duration<=0||p.position<duration) ? p.position:0;}
// Clamp skips to the episode timeline. Unknown durations allow rewind only.
inline double SkipPosition(double position,double duration,int direction){
 if(!std::isfinite(position)||!std::isfinite(duration)||direction==0)return position;
 if(direction>0&&duration<=0)return position;
 double target=std::fmax(0,position+(direction<0?-15.0:30.0));
 return duration>0?std::fmin(duration,target):target;
}
inline int Percent(const Listening& p){return p.completed?100:p.duration>0?int(std::fmin(100,std::fmax(0,100*p.position/p.duration))):0;}
}
