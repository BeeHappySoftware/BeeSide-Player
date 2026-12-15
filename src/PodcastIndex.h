#pragma once
#include <string>
#include <vector>
namespace Podcasts {
struct SearchResult { std::string title, author, url; };
std::vector<SearchResult> ParseSearch(const std::string& json);
std::string SearchURL(const std::string& term);
}
