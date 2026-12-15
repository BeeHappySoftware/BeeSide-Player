#include "PodcastLibrary.h"
#include <cassert>
#include <iostream>
#include <stdexcept>
#include <cstdio>
int main(int argc,char** argv) {
 auto f=Podcasts::Parse("<?xml version='1.0'?><rss version='2.0'><channel><title>A &amp; B</title><item><title><![CDATA[Episode <1>]]></title><enclosure url='https://example.com/a.mp3?x=1&amp;y=2' type='audio/mpeg'/></item><item><title>No audio</title></item><item><enclosure url='file:///etc/passwd'/></item></channel></rss>");
 assert(f.title=="A & B" && f.episodes.size()==1 && f.episodes[0].title=="Episode <1>" && f.episodes[0].url=="https://example.com/a.mp3?x=1&y=2");
 auto meta=Podcasts::Parse("<rss xmlns:itunes='http://www.itunes.com/dtds/podcast-1.0.dtd'><channel><title>Show</title><itunes:image href='https://example.com/cover.jpg'/><item><title>Episode</title><description><![CDATA[<p>Episode notes</p>]]></description><pubDate>Sat, 28 Nov 2026 12:00:00 GMT</pubDate><itunes:duration>01:05:29</itunes:duration><enclosure url='https://example.com/audio.mp3'/></item></channel></rss>");
 assert(meta.artwork=="https://example.com/cover.jpg" && meta.episodes.size()==1 && meta.episodes[0].description=="<p>Episode notes</p>" && meta.episodes[0].published=="Sat, 28 Nov 2026 12:00:00 GMT" && meta.episodes[0].duration=="01:05:29");
 auto standard=Podcasts::Parse("<rss><channel><image><url>https://example.com/cover.png</url></image></channel></rss>"); assert(standard.artwork=="https://example.com/cover.png");
 auto invalid=Podcasts::Parse("<rss><channel><image><url>file:///tmp/cover.png</url></image></channel></rss>"); assert(invalid.artwork.empty());
 for(auto bad:{"<rss>","<html/>","<!DOCTYPE rss [<!ENTITY x 'bad'>]><rss><channel><title>&x;</title></channel></rss>"}) {bool rejected=false;try{Podcasts::Parse(bad);}catch(const std::runtime_error&){rejected=true;}assert(rejected);}
 assert(Podcasts::Key("a")==Podcasts::Key("a") && Podcasts::Key("a")!=Podcasts::Key("b"));
 if(argc==3){std::string path=argv[2];std::atomic<bool> cancel{false};std::atomic<unsigned> progress{0};Podcasts::Fetch(argv[1],path,1024,cancel,progress);assert(Podcasts::Read(path)=="test audio\n" && progress==100);bool rejected=false;try{Podcasts::Fetch(argv[1],path,2,cancel,progress);}catch(...){rejected=true;}assert(rejected && Podcasts::Read(path)=="test audio\n");cancel=true;rejected=false;try{Podcasts::Fetch(argv[1],path,1024,cancel,progress);}catch(...){rejected=true;}assert(rejected && Podcasts::Read(path)=="test audio\n");std::remove(path.c_str());}
 std::cout<<"Podcast tests passed\n";
}
