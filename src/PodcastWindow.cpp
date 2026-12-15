#include "PodcastWindow.h"
#include "RadioWindow.h"
#include <Button.h>
#include <Bitmap.h>
#include <TranslationUtils.h>
#include <TextView.h>
#include <memory>
#include <View.h>
#include <Font.h>
#include <InterfaceDefs.h>
#include <TextControl.h>
#include <StringView.h>
#include <ListView.h>
#include <ListItem.h>
#include <ScrollView.h>
#include <MessageRunner.h>
#include <FindDirectory.h>
#include <Path.h>
#include <Entry.h>
#include <Message.h>
#include <sys/stat.h>
#include <unistd.h>
#include <sstream>
#include <algorithm>
#include <chrono>
#include <stdexcept>
namespace { enum { Add='pcad', Pick='pcpk', Remove='pcrm', Refresh='pcrf', Download='pcdl', Play='pcpl', Cancel='pcca', PollJob='pcpo', Delete='pcde', SearchDirectory='pcsd', SubscribeResult='pcsr', EpisodePick='pcep' }; }
// Keep native selection contrast while giving saved episodes a distinct row.
class EpisodeItem : public BStringItem {
public:
 EpisodeItem(const std::string& title, bool saved)
  : BStringItem((saved ? "[Saved] " + title : title).c_str()), downloaded(saved) {}
 void DrawItem(BView* owner, BRect frame, bool complete = false) override {
  if (!downloaded || IsSelected()) { BStringItem::DrawItem(owner, frame, complete); return; }
  owner->PushState();
  owner->SetHighColor(218, 238, 222); owner->FillRect(frame);
  owner->SetLowColor(218, 238, 222); owner->SetHighColor(24, 91, 48);
  BFont font; owner->GetFont(&font); font_height metrics; font.GetHeight(&metrics);
  owner->DrawString(Text(), BPoint(frame.left + 5, frame.top + (frame.Height() - metrics.ascent - metrics.descent)/2 + metrics.ascent));
  owner->PopState();
 }
private:
 bool downloaded;
};
class ArtworkView : public BView {
 std::unique_ptr<BBitmap> bitmap;
public:
 ArtworkView(BRect r):BView(r,"artwork",B_FOLLOW_LEFT|B_FOLLOW_BOTTOM,B_WILL_DRAW){}
 void SetImage(const std::string& path){ bitmap.reset(path.empty()?nullptr:BTranslationUtils::GetBitmap(path.c_str())); Invalidate(); }
 void Draw(BRect) override { auto r=Bounds(); SetHighColor(43,72,65); FillRect(r); if(bitmap && bitmap->InitCheck()==B_OK){ auto b=bitmap->Bounds(); float scale=std::min(r.Width()/std::max(1.f,b.Width()),r.Height()/std::max(1.f,b.Height())); float w=b.Width()*scale,h=b.Height()*scale; DrawBitmap(bitmap.get(),BRect((r.Width()-w)/2,(r.Height()-h)/2,(r.Width()+w)/2,(r.Height()+h)/2)); }else{ SetHighColor(207,220,211); DrawString("Podcast",BPoint(12,60)); } }
};
static std::string PlainDescription(const std::string& text){ std::string out; bool tag=false; for(char c:text){ if(c=='<'){tag=true;continue;} if(c=='>' && tag){tag=false;out+=' ';continue;} if(!tag)out+=c; } return out; }
PodcastWindow::PodcastWindow(BMessenger t): BWindow(BRect(0,0,850,750),"Bee Side Player — Podcasts",B_TITLED_WINDOW_LOOK,B_FLOATING_APP_WINDOW_FEEL,B_ASYNCHRONOUS_CONTROLS),target(t) {
 BPath path; if(find_directory(B_USER_SETTINGS_DIRECTORY,&path)==B_OK && path.Append("Audioaddict")==B_OK && path.Path()) { mkdir(path.Path(),0700); if(path.Append("podcasts")==B_OK && path.Path()) { root=path.Path(); mkdir(root.c_str(),0700); } }
 SetSizeLimits(850, 1800, 680, 1400);
 auto* panel=new BView(Bounds(),"podcastPanel",B_FOLLOW_ALL,B_WILL_DRAW);
 const rgb_color sage={207,220,211,255}, ink={31,65,57,255};
 panel->SetViewColor(sage); AddChild(panel);
 auto label=[&](BRect r,const char* name,const char* text,uint32 mode){auto* v=new BStringView(r,name,text); v->SetViewColor(sage); v->SetHighColor(ink); v->SetResizingMode(mode); panel->AddChild(v);};
 auto button=[&](BRect r,const char* text,uint32 code,uint32 mode){auto* b=new BButton(r,text,text,new BMessage(code)); b->SetTarget(this); b->SetResizingMode(mode); panel->AddChild(b);};
 const uint32 top=B_FOLLOW_LEFT|B_FOLLOW_TOP, wide=B_FOLLOW_LEFT_RIGHT|B_FOLLOW_TOP, right=B_FOLLOW_RIGHT|B_FOLLOW_TOP, bottom=B_FOLLOW_LEFT|B_FOLLOW_BOTTOM;
 label(BRect(18,10,820,32),"discoveryLabel","DISCOVER PODCASTS  /  Podcast Index",wide);
 query=new BTextControl(BRect(18,40,695,68),"query","Search", "",new BMessage(SearchDirectory)); query->SetDivider(76); query->SetTarget(this); query->SetResizingMode(wide); panel->AddChild(query);
 button(BRect(710,38,830,70),"Search",SearchDirectory,right);
 results=new BListView(BRect(18,82,810,145),"results"); results->SetResizingMode(B_FOLLOW_ALL); panel->AddChild(new BScrollView("resultScroll",results,wide,0,false,true));
 button(BRect(18,154,240,186),"Subscribe to result",SubscribeResult,top);
 url=new BTextControl(BRect(18,200,695,228),"feed","RSS URL", "",new BMessage(Add)); url->SetDivider(76); url->SetTarget(this); url->SetResizingMode(wide); panel->AddChild(url);
 button(BRect(710,198,830,230),"Add RSS",Add,right);
 label(BRect(18,244,260,266),"feedsLabel","SUBSCRIPTIONS",top);
 label(BRect(290,244,820,266),"episodesLabel","EPISODES  /  Green = saved offline",wide);
 feeds=new BListView(BRect(18,274,254,456),"feeds"); feeds->SetSelectionMessage(new BMessage(Pick)); feeds->SetTarget(this); feeds->SetResizingMode(B_FOLLOW_ALL); panel->AddChild(new BScrollView("feedScroll",feeds,B_FOLLOW_LEFT|B_FOLLOW_TOP_BOTTOM,0,false,true));
 episodes=new BListView(BRect(290,274,810,456),"episodes"); episodes->SetSelectionMessage(new BMessage(EpisodePick)); episodes->SetTarget(this); episodes->SetResizingMode(B_FOLLOW_ALL); panel->AddChild(new BScrollView("episodeScroll",episodes,B_FOLLOW_ALL,0,false,true));
 label(BRect(18,469,820,491),"detailLabel","EPISODE INFORMATION",B_FOLLOW_LEFT_RIGHT|B_FOLLOW_BOTTOM);
 artwork=new ArtworkView(BRect(18,500,130,612)); panel->AddChild(artwork);
 details=new BTextView(BRect(146,500,810,612),"details",BRect(8,8,650,104),B_FOLLOW_ALL,B_WILL_DRAW); details->MakeEditable(false); details->SetText("Select an episode to see its information."); details->SetResizingMode(B_FOLLOW_ALL); panel->AddChild(new BScrollView("detailsScroll",details,B_FOLLOW_LEFT_RIGHT|B_FOLLOW_BOTTOM,0,false,true));
 button(BRect(18,629,112,664),"Refresh",Refresh,bottom); button(BRect(120,629,265,664),"Unsubscribe",Remove,bottom);
 button(BRect(290,629,400,664),"Download",Download,bottom); button(BRect(408,629,508,664),"Play",Play,bottom); button(BRect(516,629,638,664),"Delete file",Delete,bottom); button(BRect(646,629,756,664),"Cancel",Cancel,bottom);
 status=new BStringView(BRect(18,684,830,716),"status","Search Podcast Index or paste an RSS address."); status->SetViewColor(sage); status->SetHighColor(ink); status->SetResizingMode(B_FOLLOW_LEFT_RIGHT|B_FOLLOW_BOTTOM); panel->AddChild(status);
 if(!root.empty()) { try { std::istringstream in(Podcasts::Read(root+"/subscriptions")); std::string line; while(std::getline(in,line)) if(Podcasts::IsHttp(line)) subscriptions.push_back(line); } catch(...) {} } else Status("Cannot locate settings directory.");
 RefreshLists(); timer=new BMessageRunner(BMessenger(this),new BMessage(PollJob),250000); CenterOnScreen();
}
PodcastWindow::~PodcastWindow(){ delete timer; artCancel=true; if(artJob.valid())artJob.wait(); cancel=true; if(job.valid()) job.wait(); }
void PodcastWindow::Status(const std::string& s){status->SetText(s.c_str());}
void PodcastWindow::RefreshLists(){ while(feeds->CountItems()) delete feeds->RemoveItem(int32(0)); for(const auto& u:subscriptions) { std::string label=u; try { auto f=Podcasts::Parse(Podcasts::Read(root+"/"+Podcasts::Key(u)+".rss")); if(!f.title.empty()) label=f.title; } catch(...) {} feeds->AddItem(new BStringItem(label.c_str())); } while(episodes->CountItems()) delete episodes->RemoveItem(int32(0)); for(const auto& e:feed.episodes) { episodes->AddItem(new EpisodeItem(e.title, access(Podcasts::AudioPath(root,e).c_str(),R_OK)==0)); } }
void PodcastWindow::ShowDetails(){ int i=episodes->CurrentSelection(); std::string text=feed.title; if(i>=0 && size_t(i)<feed.episodes.size()){const auto& e=feed.episodes[i]; text+="\n"+e.title; if(!e.published.empty())text+="\nPublished: "+e.published; if(!e.duration.empty())text+="    Duration: "+e.duration; text+="\n\n"+PlainDescription(e.description); } else text+="\nSelect an episode to see its information."; details->SetText(text.c_str()); }
void PodcastWindow::UpdateArtwork(){ if(desiredArt!=feed.artwork){desiredArt=feed.artwork; artwork->SetImage(""); if(!artJob.valid())activeArt.clear();} PollArtwork(); }
void PodcastWindow::PollArtwork(){
 if(artJob.valid()){if(artJob.wait_for(std::chrono::seconds(0))!=std::future_status::ready)return; auto path=artJob.get(); if(activeArt==desiredArt && !path.empty()) artwork->SetImage(path);}
 if(desiredArt.empty() || activeArt==desiredArt || root.empty())return;
 activeArt=desiredArt; auto path=root+"/"+Podcasts::Key(activeArt)+".cover"; if(access(path.c_str(),R_OK)==0){artwork->SetImage(path);return;}
 artCancel=false; artProgress=0; auto address=activeArt; try{artJob=std::async(std::launch::async,[this,path,address](){try{Podcasts::Fetch(address,path,4*1024*1024,artCancel,artProgress);return path;}catch(...){return std::string();}});}catch(...){}
}
void PodcastWindow::LoadFeed(){ int i=feeds->CurrentSelection(); if(i<0 || size_t(i)>=subscriptions.size()) return; pending=subscriptions[i]; feed={}; try {feed=Podcasts::Parse(Podcasts::Read(root+"/"+Podcasts::Key(pending)+".rss")); Status(feed.title+" — "+std::to_string(feed.episodes.size())+" episodes");}catch(...){Status("No cached feed. Select Refresh.");} while(episodes->CountItems()) delete episodes->RemoveItem(int32(0)); for(const auto& e:feed.episodes){episodes->AddItem(new EpisodeItem(e.title, access(Podcasts::AudioPath(root,e).c_str(),R_OK)==0));} ShowDetails(); UpdateArtwork(); }
void PodcastWindow::Start(bool dl){ if(root.empty()) {Status("Settings directory unavailable");return;} std::string address,path; downloading=dl; if(dl){int i=episodes->CurrentSelection(); if(i<0 || size_t(i)>=feed.episodes.size()){Status("Select an episode first");return;} int selected=feeds->CurrentSelection(); if(selected>=0 && size_t(selected)<subscriptions.size()) pending=subscriptions[selected]; auto e=feed.episodes[i]; address=e.url; path=Podcasts::AudioPath(root,e); if(access(path.c_str(),R_OK)==0){Status("Already downloaded");return;}} else {address=pending;path=root+"/"+Podcasts::Key(address)+".rss";} if(!Podcasts::IsHttp(address)){Status("Enter an HTTP or HTTPS RSS address");return;} cancel=false;progress=0; try {job=std::async(std::launch::async,[this,address,path,dl](){try {if(dl) { auto incoming=path+".incoming"; try { Podcasts::Fetch(address,incoming,1024ULL*1024*1024,cancel,progress); Podcasts::ValidateAudio(incoming); if(rename(incoming.c_str(),path.c_str())!=0) throw std::runtime_error("Cannot save episode"); } catch(...) { remove(incoming.c_str()); throw; } } else {std::string incoming=path+".incoming"; try {Podcasts::Fetch(address,incoming,8*1024*1024,cancel,progress); auto data=Podcasts::Read(incoming); Podcasts::Parse(data); Podcasts::Write(path,data); remove(incoming.c_str());}catch(...){remove(incoming.c_str());throw;}} return std::string();}catch(const std::exception& e){return std::string(e.what());}}); Status(dl?"Downloading…":"Refreshing feed…");} catch(const std::exception& e){Status(e.what());} }
void PodcastWindow::Search(){
 if(root.empty()){Status("Settings directory unavailable");return;}
 try {auto address=Podcasts::SearchURL(query->Text()); auto path=root+"/directory-search.json"; cancel=false;progress=0;searching=true;matches.clear();while(results->CountItems())delete results->RemoveItem(int32(0));
 job=std::async(std::launch::async,[this,address,path](){try{Podcasts::Fetch(address,path,4*1024*1024,cancel,progress);auto data=Podcasts::Read(path);remove(path.c_str());matches=Podcasts::ParseSearch(data);return std::string();}catch(const std::exception& e){remove(path.c_str());return std::string(e.what());}}); Status("Searching Podcast Index…");
 }catch(const std::exception& e){searching=false;Status(e.what());}
}
void PodcastWindow::Poll(){if(!job.valid())return;if(job.wait_for(std::chrono::seconds(0))!=std::future_status::ready){Status(std::string(searching?"Searching: ":downloading?"Downloading: ":"Refreshing: ")+std::to_string(progress.load())+"% (Cancel to stop)");return;} auto error=job.get(); if(searching){searching=false;if(!error.empty()){Status(error);return;}for(const auto& r:matches){auto label=r.title+(r.author.empty()?"":" — "+r.author);results->AddItem(new BStringItem(label.c_str()));}Status(std::to_string(matches.size())+" results — select a podcast to subscribe");return;} if(!error.empty()){LoadFeed();Status(error);return;} if(!downloading && std::find(subscriptions.begin(),subscriptions.end(),pending)==subscriptions.end()){auto updated=subscriptions;updated.push_back(pending);std::string data;for(auto& u:updated)data+=u+"\n";try{Podcasts::Write(root+"/subscriptions",data);subscriptions=std::move(updated);}catch(const std::exception& e){Status(e.what());return;}} int selectedEpisode=downloading?episodes->CurrentSelection():-1; RefreshLists(); auto it=std::find(subscriptions.begin(),subscriptions.end(),pending);if(it!=subscriptions.end()){feeds->Select(int32(it-subscriptions.begin()));LoadFeed(); if(selectedEpisode>=0 && selectedEpisode<episodes->CountItems()) episodes->Select(selectedEpisode);} Status(downloading?"Download complete — select episode and Play offline":"Feed updated");}
void PodcastWindow::MessageReceived(BMessage* m){ if(m->what==kMsgPodcastStatus){const char* text=nullptr; if(m->FindString("status",&text)==B_OK) Status(text); bool playing=false; if(m->FindBool("playing",&playing)==B_OK && playing && !IsHidden()) Hide(); return;} if(m->what==PollJob){PollArtwork();Poll();return;} if(m->what==EpisodePick){ShowDetails();return;} if(m->what==Cancel){cancel=true;return;} if(job.valid()){Status("Transfer in progress — cancel or wait");return;} switch(m->what){case SearchDirectory:Search();break;case SubscribeResult:{int i=results->CurrentSelection();if(i<0||size_t(i)>=matches.size()){Status("Select a search result first");break;}pending=matches[i].url;Start(false);break;}case Add:pending=url->Text();Start(false);break;case Pick:LoadFeed();break;case Refresh:{int i=feeds->CurrentSelection();if(i>=0 && size_t(i)<subscriptions.size()){pending=subscriptions[i];Start(false);}else Status("Select a subscription");break;}case Download:Start(true);break;case Remove:{int i=feeds->CurrentSelection();if(i<0||size_t(i)>=subscriptions.size())break;auto updated=subscriptions;updated.erase(updated.begin()+i);std::string data;for(auto& u:updated)data+=u+"\n";try{Podcasts::Write(root+"/subscriptions",data);subscriptions=std::move(updated);feed={};pending.clear();RefreshLists();ShowDetails();UpdateArtwork();Status("Unsubscribed; downloaded files retained");}catch(const std::exception& e){Status(e.what());}break;}case Play:case Delete:{int i=episodes->CurrentSelection();if(i<0||size_t(i)>=feed.episodes.size()){Status("Select an episode");break;}auto p=Podcasts::AudioPath(root,feed.episodes[i]);if(m->what==Delete){if(remove(p.c_str())==0){LoadFeed();if(i<episodes->CountItems())episodes->Select(i);Status("Download deleted");}else Status("No downloaded file to delete");}else{if(access(p.c_str(),R_OK)!=0){Status("Download this episode first");break;} try { Podcasts::ValidateAudio(p); } catch(const std::exception& e) { Status(e.what()); break; } entry_ref ref;if(get_ref_for_path(p.c_str(),&ref)==B_OK){BMessage play(kMsgPlayPodcast);play.AddRef("refs",&ref);play.AddString("title",feed.episodes[i].title.c_str());play.AddString("episode_url",feed.episodes[i].url.c_str()); if(target.SendMessage(&play)==B_OK) Status("Opening episode…"); else Status("Cannot contact audio player");}else Status("Download this episode first");}break;}default:BWindow::MessageReceived(m);}}
bool PodcastWindow::QuitRequested(){if(job.valid()){cancel=true;Status("Cancelling transfer; close again when finished");return false;} BMessage m(kMsgPodcastClosed);target.SendMessage(&m);return true;}

void PodcastWindow::ReloadSubscriptions(){
 if(job.valid()||root.empty())return;
 std::vector<std::string> updated;try{std::istringstream in(Podcasts::Read(root+"/subscriptions"));std::string line;while(std::getline(in,line))if(Podcasts::IsHttp(line))updated.push_back(line);}catch(...){return;}
 if(updated==subscriptions)return;
 subscriptions=std::move(updated);feed={};pending.clear();RefreshLists();ShowDetails();UpdateArtwork();
}
