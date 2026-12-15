#include "PodcastIndex.h"
#include <cassert>
#include <stdexcept>
#include <iostream>
int main(){
 auto r=Podcasts::ParseSearch(R"({"resultCount":3,"results":[{"collectionName":"Caf\u00e9 \ud83c\udfa7","artistName":"BBC","feedUrl":"https://example.org/rss","extra":{"x":[true,null,12.5]}},{"collectionName":"Bad","feedUrl":"file:///etc/passwd"},{"collectionName":"No feed"}]})");
 assert(r.size()==1 && r[0].title=="Café 🎧" && r[0].author=="BBC" && r[0].url=="https://example.org/rss");
 assert(Podcasts::ParseSearch(R"({"results":[]})").empty());
 assert(Podcasts::ParseSearch(R"({"feeds":[{"title":"Test","author":"Host","url":"https://example.org/feed"}]})").size()==1);
 for(auto s:{"{", "{}", "{\"results\":{}}", "{\"results\":[]}junk", "{\"results\":[1e]}"}){bool rejected=false;try{Podcasts::ParseSearch(s);}catch(const std::runtime_error&){rejected=true;}assert(rejected);}
 assert(Podcasts::SearchURL("BBC & café")=="https://api.podcastindex.org/search?term=BBC%20%26%20caf%C3%A9");
 std::cout<<"Podcast Index fixture tests passed\n";
}
