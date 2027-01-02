/*
Chain Model Context Protocol
*/
#pragma once

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif

#ifndef NOMINMAX
#define NOMINMAX
#endif

#include <winsock2.h>
#include <windows.h>

#ifdef IN
#undef IN
#endif

#ifdef TRUE
#undef TRUE
#endif

#ifdef FALSE
#undef FALSE
#endif

#ifdef THIS
#undef THIS
#endif
#endif

#include <fastmcpp/app.hpp>
#include <fastmcpp/mcp/handler.hpp>
#include <fastmcpp/server/streamable_http_server.hpp>

#include "runtime.h"

#include <memory>
#include <string>

struct CMCPTool {
    std::string name;
    std::string description;
    LinkFunction* callback;
};

namespace CMCP {
    void SetRuntime(Runtime* runtime);
    void InitServer(const std::string& id, const std::string& version);
    void addTool(const CMCPTool& info);
    void start(int port = 20009);
}