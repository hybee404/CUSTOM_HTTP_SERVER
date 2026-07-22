#include <boost/asio.hpp>
#include <iostream>
#include <string>
#include <memory>
#include <map>
#include <sstream>
#include <fstream>
#include <algorithm>
#include <chrono>
#include <unordered_map>

using boost::asio::ip::tcp;

struct CachedFile {
    std::string content;
    std::string content_type;
    std::chrono::steady_clock::time_point last_modified;
};


class FileCache {
public:
    bool contains(const std::string& path) const {
        return cache_.find(path) != cache_.end();
    }

    void store(const std::string& path, const std::string& content, const std::string& type) {
        cache_[path] = {content, type, std::chrono::steady_clock::now()};
    }

    const CachedFile& get(const std::string& path) const {
        return cache_.at(path);
    }

private:
    std::unordered_map<std::string, CachedFile> cache_;
};

// Global cache instance
static FileCache g_file_cache;

struct HttpRequest {
    std::string method;
    std::string path;
    std::string version;
    std::map<std::string, std::string> headers;
    std::string body;
};

class session : public std::enable_shared_from_this<session> {
public:
    session(tcp::socket socket)
        : m_socket(std::move(socket)) {}

    void run() {
        read_request();
       
    }

private:
    void read_request() {
        auto self(shared_from_this());
        boost::asio::async_read_until(m_socket, m_buffer, "\r\n\r\n",
            [this, self](boost::system::error_code ec, std::size_t bytes) {
                if (!ec) {
                    std::istream stream(&m_buffer);
                    std::string request_line;
                    std::getline(stream, request_line);
                    std::cout << "Request: " << request_line << std::endl;
                      if (!request_line.empty() && request_line.back() == '\r') request_line.pop_back();

                    std::istringstream rl(request_line);
                    HttpRequest Req;
                    rl >> Req.method>>Req.path>> Req.version;


        // Parse Headers
        std::string header_line;
        while (std::getline(stream, header_line) && header_line != "\r") {
            if (!header_line.empty() && header_line.back() == '\r') header_line.pop_back();
            auto colon = header_line.find(':');
            if (colon != std::string::npos) {
                std::string name = header_line.substr(0, colon);
                std::string value = header_line.substr(colon + 1);
                if (!value.empty() && value.front() == ' ') value.erase(0, 1);
                Req.headers[name] = value;
            }
        }

        // Read Body (if present)
        auto it = Req.headers.find("Content-Length");
        if (it != Req.headers.end()) {
            size_t content_length = std::stoul(it->second);
            std::ostringstream oss;

            if (m_buffer.size() > 0) {
                oss << &m_buffer; // remaining bytes in m_buffer
            }

            size_t have = oss.str().size();
            if (have < content_length) {
                boost::asio::read(m_socket, m_buffer, boost::asio::transfer_exactly(content_length - have));
                oss << &m_buffer;
            }

            Req.body = oss.str();
        }

        // Handle Request Type
        if (Req.method == "POST") {
            std::unordered_map<std::string, std::string> form_data;
            std::istringstream body_stream(Req.body);
            std::string pair;

            while (std::getline(body_stream, pair, '&')) {
                auto eq = pair.find('=');
                if (eq != std::string::npos) {
                    std::string key = pair.substr(0, eq);
                    std::string value = pair.substr(eq + 1);
                    std::replace(value.begin(), value.end(), '+', ' '); // replace + with space
                    form_data[key] = value;
                }
            }

            std::cout << "\n--- Form Data Received ---\n";
            for (auto &a : form_data) {
                std::cout << a.first << ": " << a.second << std::endl;
            }
                Req.body = "<h1> Your data received successfully </h1>";
               send_response(" ", "200 OK", Req);
        }else if(Req.method == "GET"){
                Req.body = "This is a get request";
               send_response(" ", "200 OK",Req);
        }else{
               send_response(" ", "405 Method Not Allowed", Req);
        }
  
                } else {
                    std::cout << "Read error: " << ec.message() << std::endl;
                }
            });
    }

  bool ends_with(const std::string& str, const std::string& suffix) {
    if (str.size() < suffix.size()) return false;
    return std::equal(suffix.rbegin(), suffix.rend(), str.rbegin());
}

    void send_response(const std::string &body, const std::string &status, const HttpRequest& Req) {
        auto self(shared_from_this());
         std::ostringstream response_stream;
           std::string root_dir = "./www"; // folder where your html files live
    std::string path = Req.path;

    if (path == "/") path = "/index.html"; // default page
    std::string file_path = root_dir + path;

    std::string file_body;
    std::string status_line = "HTTP/1.1 200 OK\r\n";
    std::string content_type = "text/plain";

    // Determine MIME type based on file extension
        if (ends_with(path, ".html")) content_type = "text/html";
        else if (ends_with(path, ".css")) content_type = "text/css";
        else if (ends_with(path, ".js")) content_type = "application/javascript";
        else if (ends_with(path, ".png")) content_type = "image/png";
        else if (ends_with(path, ".jpg") || ends_with(path, ".jpeg")) content_type = "image/jpeg";


    // Try to open file
    std::ifstream file(file_path, std::ios::binary);
    if (!file.is_open()) {
        status_line = "HTTP/1.1 404 Not Found\r\n";
        file_body = "<h1>404 Not Found</h1>";
        content_type = "text/html";
    } else {
        std::ostringstream ss;
        ss << file.rdbuf();
        file_body = ss.str();
    }


        std::string response =
            "HTTP/1.1 " + status + "\r\n" +
            "Content-Type: text/html\r\n" +
            "Content-Length: " + std::to_string(file_body.size()) + "\r\n" +
            "Connection: close\r\n\r\n" +
            file_body;
        boost::asio::async_write(m_socket, boost::asio::buffer(response),
            [this, self](boost::system::error_code ec, std::size_t) {
                if (!ec)
                    std::cout << "Response sent successfully.\n";
                else
                    std::cout << "Write error: " << ec.message() << std::endl;
                m_socket.close();
            });

    }

    tcp::socket m_socket;
    boost::asio::streambuf m_buffer;
};

class server {
public:
    server(boost::asio::io_context& io_context, short port)
        : m_acceptor(io_context, tcp::endpoint(tcp::v4(), port)) {
        accept_connection();
    }

private:
    void accept_connection() {
        m_acceptor.async_accept(
            [this](boost::system::error_code ec, tcp::socket socket) {
                if (!ec) {
                    std::cout << "New client: "
                              << socket.remote_endpoint().address().to_string()
                              << ":" << socket.remote_endpoint().port() << "\n";

                    std::make_shared<session>(std::move(socket))->run();
                } else {
                    std::cout << "Accept error: " << ec.message() << std::endl;
                }
                accept_connection();
            });
    }

    tcp::acceptor m_acceptor;
};

int main() {
    try {
        boost::asio::io_context io;
        server srv(io, 25000);
         std::cout<<"listening on port 25000"<<std::endl;
        io.run();
    } catch (std::exception& e) {
        std::cerr << "Fatal error: " << e.what() << std::endl;
    }
}
