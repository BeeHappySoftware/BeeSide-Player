#include "PodcastIndex.h"
#include "PodcastLibrary.h"
#include <stdexcept>
#include <map>
#include <cctype>
namespace Podcasts {
namespace {
struct Value { std::string str; std::map<std::string,Value> obj; std::vector<Value> arr; char kind=0; };
struct Parser {
 const std::string& s; size_t p=0;
 [[noreturn]] void fail(){throw std::runtime_error("Invalid podcast directory response");}
 void ws(){while(p<s.size() && (s[p]==' '||s[p]=='\n'||s[p]=='\r'||s[p]=='\t'))++p;}
 bool take(char c){ws();if(p<s.size()&&s[p]==c){++p;return true;}return false;}
 void need(char c){if(!take(c))fail();}
 unsigned hex(){unsigned v=0;for(int i=0;i<4;++i){if(p==s.size())fail();char c=s[p++];int n=c>='0'&&c<='9'?c-'0':c>='a'&&c<='f'?c-'a'+10:c>='A'&&c<='F'?c-'A'+10:-1;if(n<0)fail();v=v*16+n;}return v;}
 void utf(std::string& r,unsigned n){if(n<128)r+=char(n);else if(n<2048){r+=char(192|(n>>6));r+=char(128|(n&63));}else if(n<65536){r+=char(224|(n>>12));r+=char(128|((n>>6)&63));r+=char(128|(n&63));}else{r+=char(240|(n>>18));r+=char(128|((n>>12)&63));r+=char(128|((n>>6)&63));r+=char(128|(n&63));}}
 std::string string(){need('"');std::string r;while(p<s.size()){unsigned char c=s[p++];if(c=='"')return r;if(c<32)fail();if(c!='\\'){r+=char(c);continue;}if(p==s.size())fail();switch(c=s[p++]){case '"':case '\\':case '/':r+=char(c);break;case 'b':r+='\b';break;case 'f':r+='\f';break;case 'n':r+='\n';break;case 'r':r+='\r';break;case 't':r+='\t';break;case 'u':{unsigned n=hex();if(n>=0xd800&&n<=0xdbff){if(p+2>s.size()||s.substr(p,2)!="\\u")fail();p+=2;unsigned l=hex();if(l<0xdc00||l>0xdfff)fail();n=0x10000+((n-0xd800)<<10)+(l-0xdc00);}else if(n>=0xdc00&&n<=0xdfff)fail();utf(r,n);break;}default:fail();}}fail();}
 Value value(int depth=0){if(depth>40)fail();ws();if(p==s.size())fail();Value v;v.kind=s[p];if(take('{')){if(!take('}')){do{auto k=string();need(':');v.obj[k]=value(depth+1);}while(take(','));need('}');}}else if(take('[')){if(!take(']')){do{v.arr.push_back(value(depth+1));}while(take(','));need(']');}}else if(v.kind=='"')v.str=string();else if(s.compare(p,4,"true")==0||s.compare(p,4,"null")==0)p+=4;else if(s.compare(p,5,"false")==0)p+=5;else {auto digit=[&](){return p<s.size()&&s[p]>='0'&&s[p]<='9';};if(s[p]=='-')++p;if(!digit())fail();if(s[p]=='0')++p;else while(digit())++p;if(p<s.size()&&s[p]=='.'){++p;if(!digit())fail();while(digit())++p;}if(p<s.size()&&(s[p]=='e'||s[p]=='E')){++p;if(p<s.size()&&(s[p]=='+'||s[p]=='-'))++p;if(!digit())fail();while(digit())++p;}}return v;}
};
std::string field(const Value& v,const char* k){auto i=v.obj.find(k);return i!=v.obj.end()&&i->second.kind=='"'?i->second.str:std::string();}
}
std::vector<SearchResult> ParseSearch(const std::string& json){if(json.size()>4*1024*1024)throw std::runtime_error("Directory response too large");Parser p{json};auto root=p.value();p.ws();if(p.p!=json.size())p.fail();auto i=root.obj.find("results");if(i==root.obj.end())i=root.obj.find("feeds");if(i==root.obj.end()||i->second.kind!='[')p.fail();std::vector<SearchResult> out;for(auto& v:i->second.arr){auto u=field(v,"feedUrl");if(u.empty())u=field(v,"url");if(!IsHttp(u)||u.find('\0')!=std::string::npos)continue;auto t=field(v,"collectionName");if(t.empty())t=field(v,"title");auto a=field(v,"artistName");if(a.empty())a=field(v,"author");out.push_back({t.empty()?u:t,a,u});if(out.size()==100)break;}return out;}
std::string SearchURL(const std::string& term){if(term.empty()||term.size()>512)throw std::runtime_error("Enter a search term (up to 512 bytes)");std::string u="https://api.podcastindex.org/search?term=";const char* h="0123456789ABCDEF";for(unsigned char c:term){if((c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='-'||c=='_'||c=='.'||c=='~')u+=char(c);else{u+='%';u+=h[c>>4];u+=h[c&15];}}return u;}
}
