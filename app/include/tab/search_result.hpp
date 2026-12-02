/*
    Copyright 2023 dragonflylee
*/

#pragma once

#include <borealis.hpp>

#include <string>

class SearchList;

class SearchResult : public brls::Box {
public:
    SearchResult(const std::string& searchTerm);
    ~SearchResult() override;

    static brls::View* create();

private:
    void reload();

    BRLS_BIND(SearchList, searchMovie, "search/movie");
    BRLS_BIND(SearchList, searchSeries, "search/series");
    std::string searchTerm;
    brls::Event<>::Subscription sourcesSub {};
};