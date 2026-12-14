#include "web_config.hpp"

#include <mbedtls/ctr_drbg.h>
#include <mbedtls/ecp.h>
#include <mbedtls/entropy.h>
#include <mbedtls/error.h>
#include <mbedtls/md.h>
#include <mbedtls/net_sockets.h>
#include <mbedtls/oid.h>
#include <mbedtls/pk.h>
#include <mbedtls/sha256.h>
#include <mbedtls/ssl.h>
#include <mbedtls/x509_crt.h>

#include <arpa/inet.h>
#include <algorithm>
#include <cerrno>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <chrono>
#include <exception>
#include <fcntl.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
#include <utility>
#include <vector>

namespace web_config {
namespace {

constexpr std::uint16_t kPort = 8080;
constexpr std::size_t kMaxRequestBytes = 8192;
constexpr std::size_t kMaxBodyBytes = 4096;

std::string tlsError(int code) {
    char buffer[160] = {};
    mbedtls_strerror(code, buffer, sizeof(buffer));
    return buffer;
}

int socketSend(void* context, const unsigned char* data, std::size_t size) {
    const int fd = *static_cast<int*>(context);
    const ssize_t sent = send(fd, data, size, 0);
    if (sent >= 0) {
        return static_cast<int>(sent);
    }
    if (errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR) {
        return MBEDTLS_ERR_SSL_WANT_WRITE;
    }
    return MBEDTLS_ERR_NET_SEND_FAILED;
}

int socketReceive(void* context, unsigned char* data, std::size_t size) {
    const int fd = *static_cast<int*>(context);
    const ssize_t received = recv(fd, data, size, 0);
    if (received > 0) {
        return static_cast<int>(received);
    }
    if (received == 0) {
        return 0;
    }
    if (errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR) {
        return MBEDTLS_ERR_SSL_WANT_READ;
    }
    return MBEDTLS_ERR_NET_RECV_FAILED;
}

std::string lowercase(std::string text) {
    std::transform(text.begin(), text.end(), text.begin(),
                   [](unsigned char character) {
                       return static_cast<char>(std::tolower(character));
                   });
    return text;
}

bool constantTimeEqual(const std::string& first, const std::string& second) {
    if (first.size() != second.size()) {
        return false;
    }
    unsigned char difference = 0;
    for (std::size_t index = 0; index < first.size(); ++index) {
        difference |= static_cast<unsigned char>(first[index] ^ second[index]);
    }
    return difference == 0;
}

bool urlDecode(const std::string& encoded, std::string& decoded) {
    decoded.clear();
    decoded.reserve(encoded.size());
    const auto hexValue = [](char character) -> int {
        if (character >= '0' && character <= '9') return character - '0';
        if (character >= 'a' && character <= 'f') return character - 'a' + 10;
        if (character >= 'A' && character <= 'F') return character - 'A' + 10;
        return -1;
    };
    for (std::size_t index = 0; index < encoded.size(); ++index) {
        if (encoded[index] == '+') {
            decoded.push_back(' ');
        } else if (encoded[index] == '%') {
            if (index + 2 >= encoded.size()) {
                return false;
            }
            const int high = hexValue(encoded[index + 1]);
            const int low = hexValue(encoded[index + 2]);
            if (high < 0 || low < 0) {
                return false;
            }
            const char value = static_cast<char>((high << 4) | low);
            if (value == '\0') {
                return false;
            }
            decoded.push_back(value);
            index += 2;
        } else {
            decoded.push_back(encoded[index]);
        }
    }
    return true;
}

std::string trimWhitespace(const std::string& value) {
    const std::size_t first = value.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) {
        return {};
    }
    const std::size_t last = value.find_last_not_of(" \t\r\n");
    return value.substr(first, last - first + 1);
}

std::string htmlEscape(const std::string& value) {
    std::string escaped;
    for (char character : value) {
        switch (character) {
            case '&': escaped += "&amp;"; break;
            case '<': escaped += "&lt;"; break;
            case '>': escaped += "&gt;"; break;
            case '"': escaped += "&quot;"; break;
            case '\'': escaped += "&#39;"; break;
            default: escaped.push_back(character); break;
        }
    }
    return escaped;
}

std::string response(const std::string& title, const std::string& body,
                     const std::string& status) {
    const std::string html =
        "<!doctype html><html lang=\"pt-BR\"><meta charset=\"utf-8\">"
        "<meta name=\"viewport\" content=\"width=device-width,initial-scale=1\">"
        "<title>" + htmlEscape(title) + "</title>"
        "<style>body{margin:0;background:#10141b;color:#f5f7fa;font:18px "
        "system-ui,sans-serif;display:grid;min-height:100vh;place-items:center}"
        "main{max-width:560px;margin:24px;padding:32px;border-radius:20px;"
        "background:#1e222a}h1{color:#ff7043;font-size:26px}p{line-height:1.55}"
        "</style><main><h1>" + htmlEscape(title) + "</h1><p>" +
        htmlEscape(body) + "</p></main></html>";
    return "HTTP/1.1 " + status + "\r\n"
           "Content-Type: text/html; charset=utf-8\r\n"
           "Content-Length: " + std::to_string(html.size()) + "\r\n"
           "Cache-Control: no-store\r\n"
           "Connection: close\r\n\r\n" + html;
}

std::string setupPage(const std::string& token,
                      const std::string& fingerprint) {
    return "<!doctype html><html lang=\"pt-BR\"><head><meta charset=\"utf-8\">"
        "<meta name=\"viewport\" content=\"width=device-width,initial-scale=1\">"
        "<meta name=\"referrer\" content=\"no-referrer\"><title>FC27 Gemini</title>"
        "<style>*{box-sizing:border-box}body{margin:0;background:#10141b;color:#f5f7fa;"
        "font:17px system-ui,sans-serif}main{max-width:560px;margin:28px auto;padding:24px}"
        ".card{background:#1e222a;border:1px solid #343b47;border-radius:20px;"
        "padding:24px;margin:16px 0}h1{font-size:26px;margin:0 0 8px}p{color:#c1c8d2;"
        "line-height:1.5}.button{display:block;width:100%;padding:16px;border:0;"
        "border-radius:12px;background:#ff5722;color:white;text-align:center;"
        "font-weight:700;font-size:17px;text-decoration:none}input{width:100%;padding:15px;"
        "border-radius:10px;border:1px solid #596272;background:#111720;color:white;"
        "font-size:17px;margin:10px 0 14px}small{color:#aab3c0;word-break:break-all}"
        ".secure{border-left:4px solid #4caf50;padding-left:12px}</style></head>"
        "<body><main><h1>Configurar FC27 Gemini Patcher</h1>"
        "<p>Esta conexao usa HTTPS local de uso unico. Compare a impressao digital "
        "do certificado com a exibida no Switch antes de continuar.</p>"
        "<section class=\"card secure\"><strong>Certificado do Switch</strong><br>"
        "<small>SHA-256: " + htmlEscape(fingerprint) + "</small></section>"
        "<section class=\"card\"><a class=\"button\" target=\"_blank\" rel=\"noopener "
        "noreferrer\" href=\"https://aistudio.google.com/apikey\">"
        "1. Abrir Google AI Studio (Copiar Chave)</a></section>"
        "<section class=\"card\"><form method=\"POST\" action=\"/save\">"
        "<input type=\"hidden\" name=\"pairing_token\" value=\"" +
        htmlEscape(token) + "\"><label for=\"key\">Chave da API Gemini</label>"
        "<input id=\"key\" name=\"api_key\" type=\"password\" autocomplete=\"off\" "
        "placeholder=\"Cole aqui sua chave AIza...\" maxlength=\"256\" required>"
        "<button class=\"button\" type=\"submit\">"
        "2. Enviar Chave para o Nintendo Switch</button></form></section>"
        "<p>A chave nao e enviada ao Google por esta pagina. O servidor fecha "
        "automaticamente apos salvar a chave.</p></main></body></html>";
}

bool parseFormField(const std::string& body, const std::string& wanted,
                    std::string& value) {
    std::size_t start = 0;
    while (start <= body.size()) {
        const std::size_t end = body.find('&', start);
        const std::string pair = body.substr(
            start, end == std::string::npos ? std::string::npos : end - start);
        const std::size_t equals = pair.find('=');
        std::string name;
        std::string decodedValue;
        if (urlDecode(pair.substr(0, equals), name) &&
            urlDecode(equals == std::string::npos ? "" : pair.substr(equals + 1),
                      decodedValue) &&
            name == wanted) {
            value = std::move(decodedValue);
            return true;
        }
        if (end == std::string::npos) {
            break;
        }
        start = end + 1;
    }
    return false;
}

}  // namespace

struct Server::Impl {
    int listener = -1;
    int client = -1;
    bool tlsReady = false;
    bool handshakeComplete = false;
    bool requestHandled = false;
    mbedtls_entropy_context entropy;
    mbedtls_ctr_drbg_context random;
    mbedtls_pk_context privateKey;
    mbedtls_x509write_cert certificate;
    mbedtls_x509_crt tlsCertificate;
    mbedtls_ssl_config sslConfig;
    mbedtls_ssl_context ssl;
    SaveKey saveKey;
    std::string sessionToken;
    std::string serverUrl;
    std::string certFingerprint;
    std::string serverStatus;
    std::string request;
    std::string pendingResponse;
    std::size_t responseOffset = 0;
    std::size_t expectedRequestBytes = 0;
    Event pendingEvent = Event::None;
    std::chrono::steady_clock::time_point sessionStarted;
    std::chrono::steady_clock::time_point clientAccepted;

    Impl() {
        mbedtls_entropy_init(&entropy);
        mbedtls_ctr_drbg_init(&random);
        mbedtls_pk_init(&privateKey);
        mbedtls_x509write_crt_init(&certificate);
        mbedtls_x509_crt_init(&tlsCertificate);
        mbedtls_ssl_config_init(&sslConfig);
        mbedtls_ssl_init(&ssl);
    }

    ~Impl() {
        stop();
        mbedtls_ssl_free(&ssl);
        mbedtls_ssl_config_free(&sslConfig);
        mbedtls_x509write_crt_free(&certificate);
        mbedtls_x509_crt_free(&tlsCertificate);
        mbedtls_pk_free(&privateKey);
        mbedtls_ctr_drbg_free(&random);
        mbedtls_entropy_free(&entropy);
    }

    void closeClient() {
        if (client >= 0) {
            close(client);
            client = -1;
        }
        mbedtls_ssl_free(&ssl);
        mbedtls_ssl_init(&ssl);
        std::fill(request.begin(), request.end(), '\0');
        request.clear();
        pendingResponse.clear();
        responseOffset = 0;
        expectedRequestBytes = 0;
        handshakeComplete = false;
        requestHandled = false;
        pendingEvent = Event::None;
    }

    void stop() {
        closeClient();
        if (listener >= 0) {
            close(listener);
            listener = -1;
        }
        tlsReady = false;
        saveKey = {};
        sessionToken.clear();
        serverUrl.clear();
        certFingerprint.clear();
        serverStatus = "Servidor encerrado.";
    }

    bool createCertificate(std::uint32_t localAddress, std::string& error) {
        mbedtls_entropy_free(&entropy);
        mbedtls_entropy_init(&entropy);
        mbedtls_ctr_drbg_free(&random);
        mbedtls_ctr_drbg_init(&random);
        mbedtls_pk_free(&privateKey);
        mbedtls_pk_init(&privateKey);
        mbedtls_x509write_crt_free(&certificate);
        mbedtls_x509write_crt_init(&certificate);
        mbedtls_x509_crt_free(&tlsCertificate);
        mbedtls_x509_crt_init(&tlsCertificate);
        mbedtls_ssl_config_free(&sslConfig);
        mbedtls_ssl_config_init(&sslConfig);
        static const unsigned char personalization[] = "FC27-phone-key-setup";
        int result = mbedtls_ctr_drbg_seed(
            &random, mbedtls_entropy_func, &entropy,
            personalization, sizeof(personalization) - 1);
        if (result != 0) {
            error = "Falha ao inicializar o gerador criptografico: " +
                    tlsError(result);
            return false;
        }
        result = mbedtls_pk_setup(
            &privateKey, mbedtls_pk_info_from_type(MBEDTLS_PK_ECKEY));
        if (result == 0) {
            result = mbedtls_ecp_gen_key(
                MBEDTLS_ECP_DP_SECP256R1, mbedtls_pk_ec(privateKey),
                mbedtls_ctr_drbg_random, &random);
        }
        if (result != 0) {
            error = "Falha ao gerar a chave TLS temporaria: " + tlsError(result);
            return false;
        }

        mbedtls_x509write_crt_set_version(
            &certificate, MBEDTLS_X509_CRT_VERSION_3);
        mbedtls_x509write_crt_set_md_alg(&certificate, MBEDTLS_MD_SHA256);
        mbedtls_x509write_crt_set_subject_key(&certificate, &privateKey);
        mbedtls_x509write_crt_set_issuer_key(&certificate, &privateKey);
        result = mbedtls_x509write_crt_set_subject_name(
            &certificate, "CN=FC27 Gemini Patcher,O=FC27");
        if (result == 0) {
            result = mbedtls_x509write_crt_set_issuer_name(
                &certificate, "CN=FC27 Gemini Patcher,O=FC27");
        }
        if (result == 0) {
            result = mbedtls_x509write_crt_set_validity(
                &certificate, "20200101000000", "20400101000000");
        }
        unsigned char serial[16] = {};
        if (result == 0) {
            result = mbedtls_ctr_drbg_random(&random, serial, sizeof(serial));
        }
        if (result == 0) {
            serial[0] &= 0x7F;
            mbedtls_mpi serialNumber;
            mbedtls_mpi_init(&serialNumber);
            result = mbedtls_mpi_read_binary(
                &serialNumber, serial, sizeof(serial));
            if (result == 0) {
                result = mbedtls_x509write_crt_set_serial(
                    &certificate, &serialNumber);
            }
            mbedtls_mpi_free(&serialNumber);
        }
        if (result == 0) {
            result = mbedtls_x509write_crt_set_basic_constraints(
                &certificate, 0, -1);
        }
        if (result == 0) {
            result = mbedtls_x509write_crt_set_subject_key_identifier(
                &certificate);
        }
        if (result == 0) {
            in_addr address{};
            address.s_addr = localAddress;
            unsigned char subjectAltName[] = {
                0x30, 0x06, 0x87, 0x04, 0, 0, 0, 0
            };
            std::memcpy(subjectAltName + 4, &address.s_addr, 4);
            result = mbedtls_x509write_crt_set_extension(
                &certificate, MBEDTLS_OID_SUBJECT_ALT_NAME,
                sizeof(MBEDTLS_OID_SUBJECT_ALT_NAME) - 1, 0,
                subjectAltName, sizeof(subjectAltName));
        }
        if (result != 0) {
            error = "Falha ao configurar o certificado TLS: " + tlsError(result);
            return false;
        }

        std::vector<unsigned char> der(4096);
        const int derSize = mbedtls_x509write_crt_der(
            &certificate, der.data(), der.size(),
            mbedtls_ctr_drbg_random, &random);
        if (derSize <= 0) {
            error = "Falha ao criar o certificado DER: " + tlsError(derSize);
            return false;
        }
        unsigned char hash[32] = {};
        const int hashResult = mbedtls_sha256_ret(
            der.data() + der.size() - static_cast<std::size_t>(derSize),
            static_cast<std::size_t>(derSize), hash, 0);
        if (hashResult != 0) {
            error = "Falha ao calcular a impressao digital do certificado.";
            return false;
        }
        char fingerprint[32 * 3] = {};
        std::size_t used = 0;
        for (std::size_t index = 0; index < sizeof(hash); ++index) {
            const int count = std::snprintf(
                fingerprint + used, sizeof(fingerprint) - used,
                index == 0 ? "%02X" : ":%02X", hash[index]);
            if (count < 0 || static_cast<std::size_t>(count) >=
                                 sizeof(fingerprint) - used) {
                error = "Falha ao formatar a impressao digital TLS.";
                return false;
            }
            used += static_cast<std::size_t>(count);
        }
        certFingerprint = fingerprint;

        result = mbedtls_x509_crt_parse_der(
            &tlsCertificate,
            der.data() + der.size() - static_cast<std::size_t>(derSize),
            static_cast<std::size_t>(derSize));
        if (result != 0) {
            error = "Falha ao importar o certificado temporario: " + tlsError(result);
            return false;
        }
        result = mbedtls_ssl_config_defaults(
            &sslConfig, MBEDTLS_SSL_IS_SERVER, MBEDTLS_SSL_TRANSPORT_STREAM,
            MBEDTLS_SSL_PRESET_DEFAULT);
        if (result == 0) {
            mbedtls_ssl_conf_rng(
                &sslConfig, mbedtls_ctr_drbg_random, &random);
            mbedtls_ssl_conf_min_version(
                &sslConfig, MBEDTLS_SSL_MAJOR_VERSION_3,
                MBEDTLS_SSL_MINOR_VERSION_3);
            result = mbedtls_ssl_conf_own_cert(
                &sslConfig, &tlsCertificate, &privateKey);
        }
        if (result != 0) {
            error = "Falha ao configurar o servidor HTTPS: " + tlsError(result);
            return false;
        }
        return true;
    }

    bool prepareResponse(const std::string& input,
                         const std::string& requestLine,
                         const std::string& body,
                         std::size_t headerEnd) {
        pendingEvent = Event::None;
        const std::size_t firstSpace = requestLine.find(' ');
        const std::size_t secondSpace = firstSpace == std::string::npos
            ? std::string::npos : requestLine.find(' ', firstSpace + 1);
        if (firstSpace == std::string::npos ||
            secondSpace == std::string::npos) {
            pendingResponse = response("Requisicao invalida",
                                      "A requisicao HTTP nao e valida.", "400 Bad Request");
            pendingEvent = Event::Error;
            serverStatus = "Requisicao HTTP invalida.";
            return true;
        }
        const std::string method = requestLine.substr(0, firstSpace);
        const std::string target = requestLine.substr(
            firstSpace + 1, secondSpace - firstSpace - 1);

        if (method == "GET") {
            const std::size_t query = target.find("?t=");
            std::string suppliedToken;
            if (target.substr(0, query) != "/" ||
                query == std::string::npos ||
                !urlDecode(target.substr(query + 3), suppliedToken) ||
                !constantTimeEqual(suppliedToken, sessionToken)) {
                pendingResponse = response("Sessao expirada",
                    "Volte ao Nintendo Switch e gere um novo QR Code.",
                    "403 Forbidden");
                pendingEvent = Event::Error;
                serverStatus = "Sessao invalida; gere outro QR Code.";
            } else {
                const std::string html = setupPage(sessionToken, certFingerprint);
                pendingResponse = "HTTP/1.1 200 OK\r\n"
                    "Content-Type: text/html; charset=utf-8\r\n"
                    "Content-Length: " + std::to_string(html.size()) + "\r\n"
                    "Cache-Control: no-store\r\n"
                    "Connection: close\r\n\r\n" + html;
                serverStatus = "Celular conectado. Compare a impressao digital TLS.";
            }
            return true;
        }

        if (method != "POST" || target != "/save" ||
            input.size() < headerEnd + 4) {
            pendingResponse = response("Pagina nao encontrada",
                                      "A rota solicitada nao existe.", "404 Not Found");
            pendingEvent = Event::Error;
            serverStatus = "Rota HTTP desconhecida.";
            return true;
        }
        const std::string contentType = lowercase(input.substr(
            input.find("\r\n") + 2,
            headerEnd - (input.find("\r\n") + 2)));
        if (contentType.find("content-type: application/x-www-form-urlencoded") ==
            std::string::npos) {
            pendingResponse = response("Formulario invalido",
                "O formulario recebido nao usa o formato esperado.",
                "415 Unsupported Media Type");
            pendingEvent = Event::Error;
            serverStatus = "Formato de formulario invalido.";
            return true;
        }
        std::string suppliedToken;
        std::string encodedKey;
        if (!parseFormField(body, "pairing_token", suppliedToken) ||
            !constantTimeEqual(suppliedToken, sessionToken) ||
            !parseFormField(body, "api_key", encodedKey)) {
            pendingResponse = response("Sessao invalida",
                "Volte ao Switch, cancele e gere um novo QR Code.",
                "403 Forbidden");
            pendingEvent = Event::Error;
            serverStatus = "Sessao ou formulario invalido.";
            return true;
        }
        std::string apiKey = trimWhitespace(encodedKey);
        std::string saveError;
        const bool saved = saveKey && saveKey(apiKey, saveError);
        std::fill(apiKey.begin(), apiKey.end(), '\0');
        std::fill(encodedKey.begin(), encodedKey.end(), '\0');
        if (!saved) {
            pendingResponse = response("Nao foi possivel salvar a chave",
                saveError.empty() ? "Confira a chave e tente novamente." : saveError,
                "400 Bad Request");
            pendingEvent = Event::Error;
            serverStatus = saveError.empty()
                ? "Chave rejeitada; tente novamente." : saveError;
            return true;
        }
        pendingResponse = response("Chave salva com sucesso",
            "A API Key foi salva no Nintendo Switch. Pode fechar esta pagina.",
            "200 OK");
        pendingEvent = Event::KeySaved;
        serverStatus = "API Key recebida; encerrando o servidor.";
        return true;
    }

    void inspectRequest() {
        const std::size_t headerEnd = request.find("\r\n\r\n");
        if (headerEnd == std::string::npos) {
            return;
        }
        const std::size_t lineEnd = request.find("\r\n");
        if (lineEnd == std::string::npos || lineEnd > headerEnd) {
            prepareResponse(request, "", "", headerEnd);
            requestHandled = true;
            return;
        }
        const std::string requestLine = request.substr(0, lineEnd);
        if (requestLine.compare(0, 4, "GET ") == 0) {
            prepareResponse(request, requestLine, "", headerEnd);
            requestHandled = true;
            return;
        }

        std::size_t contentLength = 0;
        std::size_t header = lineEnd + 2;
        while (header < headerEnd) {
            const std::size_t end = request.find("\r\n", header);
            if (end == std::string::npos || end > headerEnd) {
                break;
            }
            const std::string line = request.substr(header, end - header);
            const std::string lowerLine = lowercase(line);
            constexpr char kContentLength[] = "content-length:";
            if (lowerLine.compare(0, sizeof(kContentLength) - 1,
                                  kContentLength) == 0) {
                const std::string number = trimWhitespace(
                    line.substr(sizeof(kContentLength) - 1));
                try {
                    contentLength = static_cast<std::size_t>(
                        std::stoul(number));
                } catch (const std::exception&) {
                    contentLength = kMaxBodyBytes + 1;
                }
            }
            header = end + 2;
        }
        if (contentLength > kMaxBodyBytes) {
            pendingResponse = response("Formulario muito grande",
                "O formulario excede o limite permitido.", "413 Payload Too Large");
            pendingEvent = Event::Error;
            serverStatus = "Formulario excede o limite de tamanho.";
            requestHandled = true;
            return;
        }
        expectedRequestBytes = headerEnd + 4 + contentLength;
        if (request.size() >= expectedRequestBytes) {
            std::string body = request.substr(headerEnd + 4, contentLength);
            prepareResponse(request, requestLine, body, headerEnd);
            std::fill(body.begin(), body.end(), '\0');
            requestHandled = true;
        }
    }
};

Server::Server() : impl_(new Impl()) {}

Server::~Server() = default;

bool Server::start(std::uint32_t localAddress, SaveKey saveKey,
                   std::string& error) {
    error.clear();
    stop();
    Impl& state = *impl_;
    if (!saveKey) {
        error = "Callback de armazenamento da API Key ausente.";
        return false;
    }
    if (!state.createCertificate(localAddress, error)) {
        state.stop();
        return false;
    }

    unsigned char randomToken[16] = {};
    const int randomResult = mbedtls_ctr_drbg_random(
        &state.random, randomToken, sizeof(randomToken));
    if (randomResult != 0) {
        error = "Falha ao criar o token de pareamento: " + tlsError(randomResult);
        state.stop();
        return false;
    }
    char tokenHex[sizeof(randomToken) * 2 + 1] = {};
    for (std::size_t index = 0; index < sizeof(randomToken); ++index) {
        std::snprintf(tokenHex + index * 2, 3, "%02x", randomToken[index]);
    }
    state.sessionToken = tokenHex;
    state.sessionStarted = std::chrono::steady_clock::now();

    state.listener = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (state.listener < 0) {
        error = "Nao foi possivel abrir o socket HTTPS local.";
        state.stop();
        return false;
    }
    int reuse = 1;
    if (setsockopt(state.listener, SOL_SOCKET, SO_REUSEADDR,
                   &reuse, sizeof(reuse)) != 0) {
        error = "Nao foi possivel configurar a reutilizacao do socket.";
        state.stop();
        return false;
    }
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_port = htons(kPort);
    address.sin_addr.s_addr = localAddress;
    if (bind(state.listener, reinterpret_cast<sockaddr*>(&address),
             sizeof(address)) != 0) {
        error = "Nao foi possivel abrir a porta 8080. Feche outro servidor e tente novamente.";
        state.stop();
        return false;
    }
    if (listen(state.listener, 1) != 0) {
        error = "Nao foi possivel iniciar o servidor HTTPS local.";
        state.stop();
        return false;
    }
    const int flags = fcntl(state.listener, F_GETFL, 0);
    if (flags < 0 ||
        fcntl(state.listener, F_SETFL, flags | O_NONBLOCK) != 0) {
        error = "Nao foi possivel habilitar o modo nao bloqueante do servidor.";
        state.stop();
        return false;
    }

    in_addr ip{};
    ip.s_addr = localAddress;
    const char* ipText = inet_ntoa(ip);
    if (ipText == nullptr) {
        error = "Nao foi possivel converter o IP local do Switch.";
        state.stop();
        return false;
    }
    state.serverUrl = "https://" + std::string(ipText) + ":" +
                      std::to_string(kPort) + "/?t=" + state.sessionToken;
    if (state.serverUrl.size() > 78) {
        error = "O endereco excede a capacidade do QR Code.";
        state.stop();
        return false;
    }

    state.saveKey = std::move(saveKey);
    state.serverStatus = "Aguardando conexao HTTPS do celular...";
    state.tlsReady = true;
    return true;
}

Server::Event Server::poll() {
    Impl& state = *impl_;
    if (!state.tlsReady || state.listener < 0) {
        return Event::None;
    }
    const auto now = std::chrono::steady_clock::now();
    if (now - state.sessionStarted > std::chrono::minutes(5)) {
        state.stop();
        state.serverStatus = "Sessao expirada. Gere um novo QR Code.";
        return Event::Error;
    }
    if (state.client >= 0 &&
        now - state.clientAccepted > std::chrono::seconds(15)) {
        state.closeClient();
        state.serverStatus = "Conexao expirada; aguardando novo celular.";
        return Event::None;
    }

    if (state.client < 0) {
        sockaddr_in peer{};
        socklen_t peerLength = sizeof(peer);
        const int accepted = accept(
            state.listener, reinterpret_cast<sockaddr*>(&peer), &peerLength);
        if (accepted < 0) {
            if (errno != EAGAIN && errno != EWOULDBLOCK && errno != EINTR) {
                state.serverStatus = "Falha ao aceitar conexao do celular.";
                return Event::Error;
            }
            return Event::None;
        }
        const int flags = fcntl(accepted, F_GETFL, 0);
        if (flags < 0 || fcntl(accepted, F_SETFL, flags | O_NONBLOCK) != 0) {
            close(accepted);
            state.serverStatus = "Falha ao configurar o socket do celular.";
            return Event::Error;
        }
        state.client = accepted;
        state.clientAccepted = now;
        if (mbedtls_ssl_setup(&state.ssl, &state.sslConfig) != 0) {
            state.serverStatus = "Falha ao iniciar a sessao TLS.";
            state.closeClient();
            return Event::Error;
        }
        mbedtls_ssl_set_bio(&state.ssl, &state.client, socketSend,
                            socketReceive, nullptr);
        state.serverStatus = "Negociando HTTPS com o celular...";
        return Event::None;
    }

    if (!state.handshakeComplete) {
        const int result = mbedtls_ssl_handshake(&state.ssl);
        if (result == MBEDTLS_ERR_SSL_WANT_READ ||
            result == MBEDTLS_ERR_SSL_WANT_WRITE) {
            return Event::None;
        }
        if (result != 0) {
            state.serverStatus = "Falha TLS. Confira a impressao digital e tente de novo.";
            state.closeClient();
            return Event::Error;
        }
        state.handshakeComplete = true;
        state.serverStatus = "HTTPS conectado; aguardando formulario.";
        return Event::None;
    }

    if (!state.requestHandled) {
        unsigned char buffer[1024];
        const int received = mbedtls_ssl_read(
            &state.ssl, buffer, sizeof(buffer));
        if (received == MBEDTLS_ERR_SSL_WANT_READ ||
            received == MBEDTLS_ERR_SSL_WANT_WRITE) {
            return Event::None;
        }
        if (received <= 0) {
            state.closeClient();
            return Event::None;
        }
        if (state.request.size() + static_cast<std::size_t>(received) >
            kMaxRequestBytes) {
            state.pendingResponse = response("Requisicao muito grande",
                "O limite da requisicao foi excedido.", "413 Payload Too Large");
            state.pendingEvent = Event::Error;
            state.requestHandled = true;
        } else {
            state.request.append(reinterpret_cast<const char*>(buffer),
                                 static_cast<std::size_t>(received));
            state.inspectRequest();
        }
        return Event::None;
    }

    if (state.responseOffset < state.pendingResponse.size()) {
        const std::size_t remaining =
            state.pendingResponse.size() - state.responseOffset;
        const std::size_t amount = std::min<std::size_t>(remaining, 1024);
        const int sent = mbedtls_ssl_write(
            &state.ssl,
            reinterpret_cast<const unsigned char*>(
                state.pendingResponse.data() + state.responseOffset),
            amount);
        if (sent == MBEDTLS_ERR_SSL_WANT_READ ||
            sent == MBEDTLS_ERR_SSL_WANT_WRITE) {
            return Event::None;
        }
        if (sent <= 0) {
            const Event event = state.pendingEvent;
            state.closeClient();
            return event == Event::KeySaved ? Event::KeySaved : Event::Error;
        }
        state.responseOffset += static_cast<std::size_t>(sent);
        if (state.responseOffset < state.pendingResponse.size()) {
            return Event::None;
        }
    }

    const int closeResult = mbedtls_ssl_close_notify(&state.ssl);
    if (closeResult == MBEDTLS_ERR_SSL_WANT_READ ||
        closeResult == MBEDTLS_ERR_SSL_WANT_WRITE) {
        return Event::None;
    }
    if (closeResult != 0) {
        const Event event = state.pendingEvent;
        state.closeClient();
        return event == Event::KeySaved ? Event::KeySaved : Event::Error;
    }

    const Event event = state.pendingEvent;
    state.closeClient();
    if (event == Event::KeySaved) {
        state.serverStatus = "API Key salva; encerrando o servidor HTTPS.";
    } else {
        state.serverStatus = "Formulario rejeitado; corrija e tente novamente.";
    }
    return event;
}

void Server::stop() {
    if (impl_ != nullptr) {
        impl_->stop();
    }
}

bool Server::active() const {
    return impl_ != nullptr && impl_->tlsReady;
}

const std::string& Server::url() const {
    return impl_->serverUrl;
}

const std::string& Server::fingerprint() const {
    return impl_->certFingerprint;
}

const std::string& Server::status() const {
    return impl_->serverStatus;
}

}  // namespace web_config
