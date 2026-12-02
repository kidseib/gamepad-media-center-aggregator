#include "tab/search_result.hpp"
#include "view/search_list.hpp"
#include "utils/config.hpp"

SearchResult::SearchResult(const std::string& searchTerm) : searchTerm(searchTerm) {
    brls::Logger::debug("Tab SearchResult: create");
    // Inflate the tab from the XML file
    this->inflateFromXMLRes("xml/tabs/search_result.xml");

    this->reload();
    // This page owns its two requests; the tab's subscription cannot refresh
    // it. Without this, rows from a switched-off source stay after Y.
    this->sourcesSub = AppConfig::instance().sourcesChanged.subscribe([this]() {
        this->reload();
    });
}

SearchResult::~SearchResult() {
    AppConfig::instance().sourcesChanged.unsubscribe(this->sourcesSub);
    brls::Logger::debug("Tab SearchResult: delete");
}

void SearchResult::reload() {
    this->searchMovie->doRequest(this->searchTerm);
    this->searchSeries->doRequest(this->searchTerm);
}