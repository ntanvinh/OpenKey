//
//  Http.h
//  VOpenKey AI, Linux
//
//  One request with libcurl, in the thread of the caller (never the main one). TLS certificates are always checked, there are no cookies.
//
#pragma once
#include <atomic>
#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace Http {

struct Request {
    std::string method = "GET";
    std::string url;
    std::vector<std::pair<std::string, std::string> > headers;
    std::string body;
    bool followRedirects = false;       //a request with a key never does: the key would go to another server
    long idleTimeout = 60;              //seconds without a byte
    std::function<void(const std::string& contentType)> started;    //before the first byte of a 2xx answer
    std::function<bool(const char* bytes, size_t count)> received;  //the body of a 2xx answer; false stops
};

struct Result {
    long status = 0;
    std::string body;                   //of an answer that is not 2xx (its first 64 KB), or all of it without `received`
    std::string error;                  //not empty when no whole answer came
    enum Failure { None, Timeout, NoConnection, Certificate, Other } failure = None;
    long long expectedBytes = 0;
};

typedef std::shared_ptr<std::atomic<bool> > Cancel;
Cancel newCancel();

Result perform(const Request& request, const Cancel& cancel);

} // namespace Http
