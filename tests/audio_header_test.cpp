#include "PodcastLibrary.h"
#include <cassert>
#include <cstdio>
#include <stdexcept>
#include <unistd.h>
int main(){char path[]="/tmp/aa-header-XXXXXX"; int fd=mkstemp(path); assert(fd>=0); close(fd);
 Podcasts::Write(path,"ID3abcdefghijklmnop"); assert(Podcasts::ValidateAudio(path)=="MPEG/ADTS");
 Podcasts::Write(path,"1234ftypabcdefghijkl"); assert(Podcasts::ValidateAudio(path)=="MP4/M4A");
 Podcasts::Write(path,"<html>error page</html>"); bool rejected=false; try{Podcasts::ValidateAudio(path);}catch(const std::runtime_error&){rejected=true;} assert(rejected); remove(path); puts("Audio header tests passed");}
