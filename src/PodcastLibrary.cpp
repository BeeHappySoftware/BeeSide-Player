#include "PodcastLibrary.h"
#include <curl/curl.h>
#include <expat.h>
#include <cstdio>
#include <cstring>
#include <cstdint>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <memory>
#include <cctype>
#include <algorithm>
#include <chrono>
#include <thread>
namespace Podcasts {
bool IsHttp(const std::string& url) { return (url.rfind("https://",0)==0 || url.rfind("http://",0)==0) && url.find_first_of("\r\n\t ")==std::string::npos; }
std::string Key(const std::string& s) { uint64_t h=14695981039346656037ULL; for(unsigned char c:s) { h^=c; h*=1099511628211ULL; } char b[17]; snprintf(b,sizeof b,"%016llx",(unsigned long long)h); return b; }
std::string AudioPath(const std::string& root,const Episode& e) { std::string ext=".mp3"; if(e.type=="audio/mp4" || e.type=="audio/x-m4a") ext=".m4a"; else if(e.type=="audio/ogg" || e.type=="application/ogg") ext=".ogg"; else if(e.type=="audio/wav" || e.type=="audio/x-wav") ext=".wav"; else if(e.type=="audio/flac") ext=".flac"; else if(e.type=="audio/aac") ext=".aac"; return root+"/"+Key(e.url)+ext; }
std::string Read(const std::string& path) { std::ifstream f(path,std::ios::binary); if(!f) throw std::runtime_error("Cannot read saved file"); std::ostringstream s; s<<f.rdbuf(); return s.str(); }
void Write(const std::string& path,const std::string& data) { std::string tmp=path+".part"; std::ofstream f(tmp,std::ios::binary|std::ios::trunc); f.write(data.data(),data.size()); f.close(); if(!f || rename(tmp.c_str(),path.c_str())!=0) { remove(tmp.c_str()); throw std::runtime_error("Cannot save file"); } }
struct Parser { Feed feed; Episode episode; int depth=0,item=0,title=0, metadata=0, image=0; std::string* field=nullptr; bool rss=false,channel=false; XML_Parser parser=nullptr; bool failed=false; };
static void XMLCALL Start(void* p,const char* name,const char** a) { auto& s=*static_cast<Parser*>(p); try { ++s.depth; std::string n(name); if(s.depth==1) s.rss=(n=="rss"); if(s.depth==2 && n=="channel") s.channel=true; if(s.depth==3 && n=="item" && s.channel) { s.item=s.depth; s.episode={}; } if(n=="title" && ((s.item && s.depth==s.item+1)||(!s.item && s.depth==3 && s.channel))) s.title=s.depth; if(!s.item && s.channel && s.depth==3 && n=="image") s.image=s.depth;
 if(!s.item && s.channel && s.depth==3 && n=="itunes:image") for(auto a0=a;*a0;a0+=2) if(std::string(a0[0])=="href" && IsHttp(a0[1])) s.feed.artwork=a0[1];
 if(s.image && s.depth==s.image+1 && n=="url" && s.feed.artwork.empty()) {s.field=&s.feed.artwork;s.metadata=s.depth;}
 if(s.item && s.depth==s.item+1) {if(n=="description") s.field=&s.episode.description; else if(n=="pubDate") s.field=&s.episode.published; else if(n=="itunes:duration") s.field=&s.episode.duration; if(s.field && !s.metadata) s.metadata=s.depth;}
 if(s.item && s.depth==s.item+1 && n=="enclosure") { std::string u,t; for(;*a;a+=2) { if(std::string(a[0])=="url") u=a[1]; if(std::string(a[0])=="type") t=a[1]; } if(IsHttp(u) && (t.empty() || t.rfind("audio/",0)==0 || t=="application/ogg" || t=="application/octet-stream") && s.episode.url.empty()) { s.episode.url=u; s.episode.type=t; } } } catch(...) { s.failed=true; XML_StopParser(s.parser,XML_FALSE); } }
static void XMLCALL Text(void* p,const char* t,int n) { auto& s=*static_cast<Parser*>(p); try { if(s.field && s.field->size()<16384) s.field->append(t,std::min<size_t>(n,16384-s.field->size())); if(s.title) { auto& out=s.item?s.episode.title:s.feed.title; if(out.size()<4096) out.append(t,std::min<size_t>(n,4096-out.size())); } } catch(...) { s.failed=true; XML_StopParser(s.parser,XML_FALSE); } }
static void XMLCALL End(void* p,const char*) { auto& s=*static_cast<Parser*>(p); try { if(s.metadata==s.depth){s.metadata=0;s.field=nullptr;} if(s.image==s.depth)s.image=0; if(s.title==s.depth) s.title=0; if(s.item==s.depth) { if(!s.episode.url.empty() && s.feed.episodes.size()<5000) { if(s.episode.title.empty()) s.episode.title="Untitled episode"; s.feed.episodes.push_back(std::move(s.episode)); } s.item=0; } --s.depth; } catch(...) { s.failed=true; XML_StopParser(s.parser,XML_FALSE); } }
static void XMLCALL Doctype(void* p,const char*,const char*,const char*,int) { auto& s=*static_cast<Parser*>(p); XML_StopParser(s.parser,XML_FALSE); }
Feed Parse(const std::string& xml) { if(xml.size()>8*1024*1024) throw std::runtime_error("Feed too large"); Parser s; auto parser=XML_ParserCreate(nullptr); if(!parser) throw std::runtime_error("Cannot allocate parser"); s.parser=parser; XML_SetUserData(parser,&s); XML_SetElementHandler(parser,Start,End); XML_SetCharacterDataHandler(parser,Text); XML_SetStartDoctypeDeclHandler(parser,Doctype); bool ok=XML_Parse(parser,xml.data(),static_cast<int>(xml.size()),XML_TRUE)==XML_STATUS_OK; XML_ParserFree(parser); if(!ok || s.failed || !s.rss || !s.channel) throw std::runtime_error("Invalid or unsupported RSS feed"); if(!IsHttp(s.feed.artwork)) s.feed.artwork.clear(); return s.feed; }
struct OpmlState { std::vector<std::string> urls; XML_Parser parser; bool root=false; int depth=0; };
static void XMLCALL OpmlStart(void* p,const char* n,const char** a){auto& s=*static_cast<OpmlState*>(p);try{if(++s.depth==1)s.root=std::string(n)=="opml";if(s.root&&std::string(n)=="outline")for(;*a;a+=2)if(std::string(a[0])=="xmlUrl"&&IsHttp(a[1])&&s.urls.size()<500&&std::find(s.urls.begin(),s.urls.end(),a[1])==s.urls.end())s.urls.emplace_back(a[1]);}catch(...){XML_StopParser(s.parser,XML_FALSE);}}
static void XMLCALL OpmlEnd(void* p,const char*){--static_cast<OpmlState*>(p)->depth;}
static void XMLCALL OpmlDoctype(void* p,const char*,const char*,const char*,int){XML_StopParser(static_cast<OpmlState*>(p)->parser,XML_FALSE);}
std::vector<std::string> ParseOpml(const std::string& xml){if(xml.size()>2*1024*1024)throw std::runtime_error("OPML too large");auto parser=XML_ParserCreate(nullptr);if(!parser)throw std::runtime_error("Cannot allocate parser");OpmlState s{{},parser};XML_SetUserData(parser,&s);XML_SetElementHandler(parser,OpmlStart,OpmlEnd);XML_SetStartDoctypeDeclHandler(parser,OpmlDoctype);bool ok=XML_Parse(parser,xml.data(),int(xml.size()),XML_TRUE)==XML_STATUS_OK;XML_ParserFree(parser);if(!ok||!s.root)throw std::runtime_error("Invalid OPML");return s.urls;}
std::string MakeOpml(const std::vector<std::string>& urls){std::string out="<?xml version=\"1.0\" encoding=\"UTF-8\"?><opml version=\"2.0\"><head><title>Bee Side Player subscriptions</title></head><body>";for(auto& u:urls){if(!IsHttp(u))continue;std::string escaped;for(char c:u){if(c=='&')escaped+="&amp;";else if(c=='<')escaped+="&lt;";else if(c=='\"')escaped+="&quot;";else if(c=='>')escaped+="&gt;";else escaped+=c;}out+="<outline type=\"rss\" text=\""+escaped+"\" xmlUrl=\""+escaped+"\"/>";}return out+"</body></opml>";}
std::string ValidateAudio(const std::string& path) {
 std::ifstream f(path,std::ios::binary); unsigned char b[16]={}; f.read(reinterpret_cast<char*>(b),sizeof b); auto n=f.gcount();
 if(n<12) throw std::runtime_error("Audio file missing or too short");
 std::string format;
 if(!memcmp(b,"ID3",3) || (b[0]==255 && (b[1]&0xe0)==0xe0)) format="MPEG/ADTS";
 else if(!memcmp(b+4,"ftyp",4)) format="MP4/M4A";
 else if(!memcmp(b,"OggS",4)) format="Ogg";
 else if(!memcmp(b,"fLaC",4)) format="FLAC";
 else if(!memcmp(b,"RIFF",4) && !memcmp(b+8,"WAVE",4)) format="WAV";
 else if(!memcmp(b,"FORM",4)) format="AIFF";
 else throw std::runtime_error("Unrecognized audio header; delete and download again");
 f.clear(); f.seekg(0,std::ios::end); fprintf(stderr,"[podcast] %s: %s, %lld bytes\n",path.c_str(),format.c_str(),(long long)f.tellg()); return format;
}
// Resume only a representation with a strong ETag and a verified byte range.
struct Transfer {
 FILE* f; size_t limit,bytes; const std::atomic<bool>& cancel; std::atomic<unsigned>& progress;
 size_t offset=0; long status=0; std::string etag,expected; long long first=-1,last=-1,total=-1;
 bool accepted=false;
};
static size_t Header(char* p,size_t a,size_t b,void* ctx) {
 auto& t=*static_cast<Transfer*>(ctx); size_t n=a*b;
 try {
  std::string line(p,n), lower=line;
  for(auto& c:lower)c=static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  if(lower.rfind("http/",0)==0){t.status=0; sscanf(line.c_str(),"%*s %ld",&t.status);t.etag.clear();t.first=t.last=t.total=-1;t.accepted=false;}
  else if(lower.rfind("etag:",0)==0){auto v=line.substr(5);auto begin=v.find_first_not_of(" \t\r\n");auto end=v.find_last_not_of(" \t\r\n");if(begin!=std::string::npos)t.etag=v.substr(begin,end-begin+1);}
  else if(lower.rfind("content-range:",0)==0)sscanf(lower.c_str()+14," bytes %lld-%lld/%lld",&t.first,&t.last,&t.total);
  else if(line=="\r\n"||line=="\n")t.accepted=t.offset ? t.status==206 && t.etag==t.expected && t.first==static_cast<long long>(t.offset) && t.last>=t.first && t.total==t.last+1 && static_cast<unsigned long long>(t.total)<=t.limit : t.status==200;
  return n;
 }catch(...){return 0;}
}
static size_t Receive(char* p,size_t a,size_t b,void* ctx) { auto& t=*static_cast<Transfer*>(ctx); size_t n=a*b; if(t.cancel) return 0; if(!t.accepted)return t.status>=300 && t.status<400?n:0; if(n>t.limit-t.bytes)return 0; size_t written=fwrite(p,1,n,t.f); t.bytes+=written; return written; }
static int Progress(void* ctx,curl_off_t total,curl_off_t now,curl_off_t,curl_off_t) { auto& t=*static_cast<Transfer*>(ctx); if(total>0 && t.accepted) t.progress=static_cast<unsigned>(std::min(99.0,100.0*(t.offset+double(now))/(t.offset+double(total)))); return t.cancel?1:0; }
static bool Strong(const std::string& tag){return tag.size()>=2 && tag.front()=='"' && tag.back()=='"';}
void Fetch(const std::string& url,const std::string& path,size_t limit,const std::atomic<bool>& cancel,std::atomic<unsigned>& progress) {
 if(!IsHttp(url)) throw std::runtime_error("Use an HTTP or HTTPS URL");
 static const auto init=curl_global_init(CURL_GLOBAL_DEFAULT); if(init!=CURLE_OK) throw std::runtime_error("Network initialization failed");
 const bool episode=limit>=1024ULL*1024*1024;
 std::string tmp=path+".part",etag; size_t offset=0; std::string error="Cannot save download";
 const std::string meta=tmp+".resume";
 // Only a cleanly closed partial with matching URL, length and strong ETag is reusable.
 if(episode){try{std::istringstream in(Read(meta));std::string savedUrl,tag;size_t saved=0;std::getline(in,savedUrl);std::getline(in,tag);in>>saved;std::ifstream partial(tmp,std::ios::binary|std::ios::ate);if(savedUrl==url&&Strong(tag)&&saved>0&&saved<limit&&partial&&partial.tellg()==static_cast<std::streamoff>(saved)){offset=saved;etag=tag;}}catch(...){}remove(meta.c_str());}
 // Each interface has its own temporary destination; never expose partial audio.
 for(unsigned attempt=0;attempt<(episode?4u:1u) && !cancel;++attempt){
  std::unique_ptr<CURL,decltype(&curl_easy_cleanup)> c(curl_easy_init(),curl_easy_cleanup); if(!c) throw std::runtime_error("Network initialization failed");
  FILE* f=fopen(tmp.c_str(),offset?"ab":"wb"); if(!f) throw std::runtime_error("Cannot open download file");
  Transfer t{f,limit,offset,cancel,progress,offset,0,{},etag};
  if(!offset)progress=0;
  curl_easy_setopt(c.get(),CURLOPT_URL,url.c_str()); curl_easy_setopt(c.get(),CURLOPT_FOLLOWLOCATION,1L); curl_easy_setopt(c.get(),CURLOPT_MAXREDIRS,8L);
#if LIBCURL_VERSION_NUM >= 0x075500
  curl_easy_setopt(c.get(),CURLOPT_PROTOCOLS_STR,"http,https"); curl_easy_setopt(c.get(),CURLOPT_REDIR_PROTOCOLS_STR,"http,https");
#else
  curl_easy_setopt(c.get(),CURLOPT_PROTOCOLS,CURLPROTO_HTTP|CURLPROTO_HTTPS); curl_easy_setopt(c.get(),CURLOPT_REDIR_PROTOCOLS,CURLPROTO_HTTP|CURLPROTO_HTTPS);
#endif
  std::string range,ifrange; struct curl_slist* headers=nullptr;
  if(offset){range=std::to_string(offset)+"-";ifrange="If-Range: "+etag;headers=curl_slist_append(nullptr,ifrange.c_str());if(!headers){fclose(f);remove(tmp.c_str());throw std::runtime_error("Cannot allocate resume header");}curl_easy_setopt(c.get(),CURLOPT_HTTPHEADER,headers);curl_easy_setopt(c.get(),CURLOPT_RANGE,range.c_str());}
  curl_easy_setopt(c.get(),CURLOPT_FAILONERROR,1L); curl_easy_setopt(c.get(),CURLOPT_CONNECTTIMEOUT,episode?30L:15L); curl_easy_setopt(c.get(),CURLOPT_LOW_SPEED_LIMIT,1L); curl_easy_setopt(c.get(),CURLOPT_LOW_SPEED_TIME,episode?120L:30L); curl_easy_setopt(c.get(),CURLOPT_TIMEOUT,episode?0L:1800L); curl_easy_setopt(c.get(),CURLOPT_NOSIGNAL,1L); curl_easy_setopt(c.get(),CURLOPT_USERAGENT,"Bee-Side-Player/0.9.12");
  curl_easy_setopt(c.get(),CURLOPT_HEADERFUNCTION,Header);curl_easy_setopt(c.get(),CURLOPT_HEADERDATA,&t);curl_easy_setopt(c.get(),CURLOPT_WRITEFUNCTION,Receive); curl_easy_setopt(c.get(),CURLOPT_WRITEDATA,&t); curl_easy_setopt(c.get(),CURLOPT_NOPROGRESS,0L); curl_easy_setopt(c.get(),CURLOPT_XFERINFOFUNCTION,Progress); curl_easy_setopt(c.get(),CURLOPT_XFERINFODATA,&t);
  char detail[CURL_ERROR_SIZE]={};curl_easy_setopt(c.get(),CURLOPT_ERRORBUFFER,detail);
  fprintf(stderr,"[download] attempt %u, offset=%llu\n",attempt+1,(unsigned long long)offset);
  auto result=curl_easy_perform(c.get()); long http=0; char* mime=nullptr; double seconds=0,speed=0;curl_easy_getinfo(c.get(),CURLINFO_RESPONSE_CODE,&http); curl_easy_getinfo(c.get(),CURLINFO_CONTENT_TYPE,&mime);curl_easy_getinfo(c.get(),CURLINFO_TOTAL_TIME,&seconds);
  speed=seconds>0?(t.bytes-offset)/seconds:0;
  fprintf(stderr,"[download] HTTP %ld, %s, %llu bytes, curl=%d, %.1fs, %.0f B/s, %s\n",http,mime?mime:"unknown",(unsigned long long)t.bytes,(int)result,seconds,speed,detail);
  curl_slist_free_all(headers);int closed=fclose(f);
  if(result==CURLE_OK && !closed && !cancel && t.accepted && t.bytes && (!offset || t.bytes==static_cast<size_t>(t.total))){if(rename(tmp.c_str(),path.c_str())==0){remove(meta.c_str());progress=100;return;}error="Cannot save download";break;}
  error=closed?"Cannot write download":result!=CURLE_OK?(detail[0]?detail:curl_easy_strerror(result)):"Incomplete or unexpected HTTP response";
  bool retry=result==CURLE_OPERATION_TIMEDOUT||result==CURLE_PARTIAL_FILE||result==CURLE_RECV_ERROR||result==CURLE_SEND_ERROR||result==CURLE_COULDNT_CONNECT||result==CURLE_GOT_NOTHING||http==408||http==429||http==500||http==502||http==503||http==504;
  if(offset && !t.accepted && (http==200||http==206||http==416)){retry=true;offset=0;etag.clear();}
  else if(t.accepted && Strong(t.etag) && t.bytes>0 && t.bytes<limit){offset=t.bytes;etag=t.etag;}
  else if(!offset || t.accepted){offset=0;etag.clear();}
  if(closed){offset=0;etag.clear();}
  if(closed||!retry||!episode||attempt==3||cancel)break;
  fprintf(stderr,"[download] retrying (%s), %s\n",error.c_str(),offset?"resuming partial file":"starting again");
  for(unsigned i=0;i<10*(attempt+1)&&!cancel;++i)std::this_thread::sleep_for(std::chrono::milliseconds(100));
 }
 if(episode&&offset>0&&Strong(etag)){try{Write(meta,url+"\n"+etag+"\n"+std::to_string(offset)+"\n");throw std::runtime_error(cancel?"Cancelled — partial saved":error+" — partial saved");}catch(const std::runtime_error& e){if(std::string(e.what()).find("partial saved")!=std::string::npos)throw;}}
 remove(meta.c_str());remove(tmp.c_str());throw std::runtime_error(cancel?"Cancelled":error);
}
}
