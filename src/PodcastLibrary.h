#pragma once
#include <atomic>
#include <string>
#include <vector>
namespace Podcasts {
struct Episode { std::string title, url, type, description, published, duration; };
struct Feed { std::string title, artwork; std::vector<Episode> episodes; };
std::vector<std::string> ParseOpml(const std::string& xml);
std::string MakeOpml(const std::vector<std::string>& urls);
bool IsHttp(const std::string& url);
Feed Parse(const std::string& xml);
std::string Key(const std::string& value);
std::string AudioPath(const std::string& root, const Episode& episode);
std::string Read(const std::string& path);
void Write(const std::string& path, const std::string& data);
std::string ValidateAudio(const std::string& path);
void Fetch(const std::string& url, const std::string& path, size_t limit,
 const std::atomic<bool>& cancel, std::atomic<unsigned>& progress);
}
