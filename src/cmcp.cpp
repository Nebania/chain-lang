
#include <cmcp.h>

#include <unordered_map>
#include <mutex>
#include <stdexcept>
#include <iostream>
#include <condition_variable>
#include <vector>
#include <string>

namespace CMCP {

    namespace {
        std::unique_ptr<fastmcpp::FastMCP> app;

        std::string serverName;
        std::string serverVersion;

        std::unordered_map<std::string, CMCPTool> tools;
        std::mutex toolsMutex;

        std::unique_ptr<
            fastmcpp::server::StreamableHttpServerWrapper
        > httpServer;

        std::mutex serverMutex;
        std::condition_variable serverCv;

        bool shutdownRequested = false;
        bool initialized = false;

        Runtime* runtimeInstance = nullptr;
    }

    // Connect the ChainLang runtime.
    void SetRuntime(Runtime* runtime) {
        if (!runtime)
            throw std::invalid_argument(
                "Cannot set a null Runtime"
            );

        runtimeInstance = runtime;

        std::cout << "[CMCP] Runtime connected\n";
    }

    // Initialize the MCP server.
    void InitServer(
        const std::string& id,
        const std::string& version
    ) {
        std::cout << "[CMCP] Initializing "
                  << id << " v" << version << '\n';

        if (app)
            throw std::runtime_error(
                "MCP server already initialized"
            );

        serverName = id;
        serverVersion = version;

        app = std::make_unique<fastmcpp::FastMCP>(
            id,
            version
        );

        initialized = true;
    }

    // Register a ChainLang function as an MCP tool.
    void addTool(const CMCPTool& info) {

        if (!app)
            throw std::runtime_error(
                "MCP server is not initialized"
            );

        if (!runtimeInstance)
            throw std::runtime_error(
                "ChainLang Runtime is not connected"
            );

        if (info.name.empty() || !info.callback)
            throw std::invalid_argument(
                "Invalid MCP tool"
            );

        if (!info.callback->declaration)
            throw std::invalid_argument(
                "Tool callback has no function declaration"
            );

        std::lock_guard<std::mutex> lock(toolsMutex);

        if (tools.find(info.name) != tools.end())
            throw std::runtime_error(
                "Tool already registered"
            );

        auto* callback = info.callback;
        FuncDecl* fn = callback->declaration;

        // Build MCP input schema.
        fastmcpp::Json properties =
            fastmcpp::Json::object();

        fastmcpp::Json required =
            fastmcpp::Json::array();

        for (const auto& param : fn->params) {

            properties[param] = {
                {"type", "string"},
                {"description",
                    "ChainLang parameter: " + param}
            };

            required.push_back(param);
        }

        fastmcpp::Json schema = {
            {"type", "object"},
            {"properties", properties},
            {"required", required}
        };

        // Register the actual callback.
        app->tool(
            info.name,
            schema,
            [callback](const fastmcpp::Json& args)
                -> fastmcpp::Json {

                if (!runtimeInstance)
                    throw std::runtime_error(
                        "ChainLang Runtime is not connected"
                    );

                if (!args.is_object())
                    throw std::runtime_error(
                        "MCP arguments must be a JSON object"
                    );

                FuncDecl* fn = callback->declaration;

                if (!fn)
                    throw std::runtime_error(
                        "Invalid ChainLang callback"
                    );

                std::vector<Obj> chainArgs;
                chainArgs.reserve(fn->params.size());

                // Convert arguments in declaration order.
                for (const auto& param : fn->params) {

                    auto it = args.find(param);

                    if (it == args.end()) {
                        throw std::runtime_error(
                            "Missing MCP argument: " + param
                        );
                    }

                    const auto& value = it.value();

                    if (value.is_string()) {
                        chainArgs.emplace_back(
                            value.get<std::string>()
                        );
                    }
                    else if (value.is_boolean()) {
                        chainArgs.emplace_back(
                            value.get<bool>()
                        );
                    }
                    else if (value.is_number_integer()) {
                        chainArgs.emplace_back(
                            value.get<int>()
                        );
                    }
                    else if (value.is_number_float()) {
                        chainArgs.emplace_back(
                            value.get<double>()
                        );
                    }
                    else if (value.is_null()) {
                        chainArgs.emplace_back(Obj());
                    }
                    else {
                        throw std::runtime_error(
                            "Unsupported argument type for '" +
                            param + "'"
                        );
                    }
                }

                // Execute the ChainLang function.
                Obj result = runtimeInstance->invokeFunction(
                    callback,
                    chainArgs
                );

                // Convert result to MCP JSON.
                if (std::holds_alternative<std::string>(
                        result.as))
                    return std::get<std::string>(result.as);

                if (std::holds_alternative<int>(
                        result.as))
                    return std::get<int>(result.as);

                if (std::holds_alternative<double>(
                        result.as))
                    return std::get<double>(result.as);

                if (std::holds_alternative<bool>(
                        result.as))
                    return std::get<bool>(result.as);

                return nullptr;
            }
        );

        tools.emplace(info.name, info);

        std::cout << "[CMCP] Tool registered: "
                  << info.name << '\n';
    }

    // Start the MCP HTTP server.
    void start(int port) {

        std::cout << "[CMCP] Starting server on port "
                  << port << '\n';

        if (!app)
            throw std::runtime_error(
                "MCP server is not initialized"
            );

        if (httpServer)
            throw std::runtime_error(
                "MCP server is already running"
            );

        auto handler =
            fastmcpp::mcp::make_mcp_handler(*app);

        httpServer = std::make_unique<
            fastmcpp::server::StreamableHttpServerWrapper
        >(
            handler,
            "127.0.0.1",
            port,
            "/mcp"
        );

        httpServer->start();

        std::cout << "[CMCP] Server listening on "
                  << "http://127.0.0.1:"
                  << port << "/mcp\n";

        // Keep ChainLang alive.
        std::unique_lock<std::mutex> lock(serverMutex);

        serverCv.wait(lock, [] {
            return shutdownRequested;
        });
    }

}
