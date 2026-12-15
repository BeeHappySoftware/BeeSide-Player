#include "PodcastLibrary.h"
#include <cassert>
#include <stdexcept>
int main(){using namespace Podcasts;std::vector<std::string> urls={"https://example.org/rss?a=1&b=2","http://example.net/feed"};assert(ParseOpml(MakeOpml(urls))==urls);assert(ParseOpml("<opml><body><outline><outline xmlUrl='https://example.org/rss'/><outline xmlUrl='https://example.org/rss'/></outline><outline xmlUrl='file:///tmp/a'/></body></opml>").size()==1);bool rejected=false;try{ParseOpml("<!DOCTYPE opml [<!ENTITY x 'bad'>]><opml/>");}catch(const std::runtime_error&){rejected=true;}assert(rejected);}
