#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <string>

namespace web_config {

class Server {
public:
    enum class Event {
        None,
        KeySaved,
        Error
    };

    using SaveKey =
        std::function<bool(const std::string&, std::string&)>;

    Server();
    ~Server();

    Server(const Server&) = delete;
    Server& operator=(const Server&) = delete;

    bool start(std::uint32_t localAddress, SaveKey saveKey,
               std::string& error);
    Event poll();
    void stop();
    bool active() const;
    const std::string& url() const;
    const std::string& fingerprint() const;
    const std::string& status() const;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

}  // namespace web_config
