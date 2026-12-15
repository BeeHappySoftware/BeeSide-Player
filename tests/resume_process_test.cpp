#include "PodcastLibrary.h"
#include <atomic>
#include <thread>
#include <chrono>
#include <cstdio>
int main(int argc,char** argv){if(argc!=4)return 2;std::atomic<bool> cancel{false};std::atomic<unsigned> progress{0};std::atomic<bool> done{false};bool interrupt=std::string(argv[3])=="cancel";std::thread watcher([&]{while(!done){if(interrupt&&progress>=20){cancel=true;return;}std::this_thread::sleep_for(std::chrono::milliseconds(5));}});bool ok=false;try{Podcasts::Fetch(argv[1],argv[2],1024ULL*1024*1024,cancel,progress);ok=true;}catch(const std::exception& e){fprintf(stderr,"%s\n",e.what());}done=true;watcher.join();return ok!=interrupt?0:1;}
