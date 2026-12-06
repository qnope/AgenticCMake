#include <chrono>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <string>

#include <gtest/gtest.h>

#include <QHostAddress>
#include <QTcpServer>
#include <QTcpSocket>

#include "temp_folder.h"
#include "loader/file_fetcher.h"

namespace agentic_cmake::loader {
namespace {

namespace fs = std::filesystem;
using namespace std::chrono_literals;

bool names(const std::string& error, const std::string& part) {
    return error.find(part) != std::string::npos;
}

// A fresh empty folder named after the test, so that tests running in parallel never share it.
fs::path test_folder(const std::string& name) {
    const auto dir = agentic_cmake::tests::process_temp_folder() / "file_fetcher_test" / name;
    fs::remove_all(dir);
    fs::create_directories(dir);
    return dir;
}

TEST(LocalFileReader, ExistingFileGivesItsText) {
    const auto root = test_folder("ExistingFileGivesItsText");
    fs::create_directories(root / "lib");
    std::ofstream{root / "lib/CMakeLists.txt", std::ios::binary} << "add_library(core)\n";

    const auto text = local_file_reader(root)("lib/CMakeLists.txt");

    ASSERT_TRUE(text.has_value()) << text.error();
    EXPECT_EQ(*text, "add_library(core)\n");
}

TEST(LocalFileReader, MissingFileGivesAnErrorThatNamesThePath) {
    const auto root = test_folder("MissingFileGivesAnErrorThatNamesThePath");

    const auto text = local_file_reader(root)("missing/CMakeLists.txt");

    ASSERT_FALSE(text.has_value());
    EXPECT_TRUE(names(text.error(), "missing/CMakeLists.txt")) << text.error();
}

TEST(LocalFileReader, FolderGivesAnErrorThatNamesThePath) {
    const auto root = test_folder("FolderGivesAnErrorThatNamesThePath");
    fs::create_directories(root / "lib");

    const auto text = local_file_reader(root)("lib");

    ASSERT_FALSE(text.has_value());
    EXPECT_TRUE(names(text.error(), "lib")) << text.error();
}

TEST(LocalFileReader, EmptyPathGivesAnError) {
    const auto root = test_folder("EmptyPathGivesAnError");

    const auto text = local_file_reader(root)("");

    ASSERT_FALSE(text.has_value());
}

// A server on 127.0.0.1 that answers each request with `response` (nothing when empty) and records
// the path of the last request. It runs in the event loop of the reader that waits for its answer.
class TestServer {
public:
    explicit TestServer(std::string response) : response_{std::move(response)} {
        server_.listen(QHostAddress::LocalHost);
        QObject::connect(&server_, &QTcpServer::newConnection, [this] { answer(server_.nextPendingConnection()); });
    }

    std::string root_url() const {
        return "http://127.0.0.1:" + std::to_string(server_.serverPort()) + "/o/r/CMakeLists.txt";
    }

    const std::string& requested_path() const { return requested_path_; }

private:
    void answer(QTcpSocket* socket) {
        QObject::connect(socket, &QTcpSocket::readyRead, socket, [this, socket] {
            const auto request = socket->readAll().toStdString();
            const auto start = request.find(' ') + 1;
            requested_path_ = request.substr(start, request.find(' ', start) - start);
            if (!response_.empty()) {
                socket->write(response_.data(), static_cast<std::int64_t>(response_.size()));
                socket->disconnectFromHost();
            }
        });
    }

    QTcpServer server_;
    std::string response_;
    std::string requested_path_;
};

// The URL of `relative_path` next to the root CMakeLists.txt at `root_url`.
std::string next_to_root(const std::string& root_url, const std::string& relative_path) {
    return root_url.substr(0, root_url.rfind('/') + 1) + relative_path;
}

std::string http_answer(const std::string& status, const std::string& body) {
    return "HTTP/1.1 " + status + "\r\nContent-Type: text/plain\r\nContent-Length: " + std::to_string(body.size()) +
           "\r\nConnection: close\r\n\r\n" + body;
}

TEST(HttpFileReader, OkAnswerGivesItsBody) {
    TestServer server{http_answer("200 OK", "add_library(core)\n")};

    const auto text = http_file_reader(server.root_url(), 5s)("lib/CMakeLists.txt");

    ASSERT_TRUE(text.has_value()) << text.error();
    EXPECT_EQ(*text, "add_library(core)\n");
}

TEST(HttpFileReader, RelativePathIsRequestedNextToTheRoot) {
    TestServer server{http_answer("200 OK", "")};

    const auto text = http_file_reader(server.root_url(), 5s)("lib/CMakeLists.txt");

    ASSERT_TRUE(text.has_value()) << text.error();
    EXPECT_EQ(server.requested_path(), "/o/r/lib/CMakeLists.txt");
}

TEST(HttpFileReader, PathLeavingTheRootGivesAnError) {
    TestServer server{http_answer("200 OK", "x")};

    const auto text = http_file_reader(server.root_url(), 5s)("../x/CMakeLists.txt");

    ASSERT_FALSE(text.has_value());
    EXPECT_TRUE(names(text.error(), "../x/CMakeLists.txt")) << text.error();
    EXPECT_EQ(server.requested_path(), "");
}

TEST(HttpFileReader, NotFoundAnswerGivesAnErrorThatNamesTheUrl) {
    TestServer server{http_answer("404 Not Found", "no such file")};

    const auto text = http_file_reader(server.root_url(), 5s)("missing/CMakeLists.txt");

    ASSERT_FALSE(text.has_value());
    EXPECT_TRUE(names(text.error(), next_to_root(server.root_url(), "missing/CMakeLists.txt"))) << text.error();
    EXPECT_TRUE(names(text.error(), "HTTP 404")) << text.error();
}

TEST(HttpFileReader, ServerThatNeverAnswersGivesAnErrorAfterTheTimeout) {
    TestServer server{""};
    const auto started = std::chrono::steady_clock::now();

    const auto text = http_file_reader(server.root_url(), 200ms)("lib/CMakeLists.txt");

    ASSERT_FALSE(text.has_value());
    EXPECT_TRUE(names(text.error(), next_to_root(server.root_url(), "lib/CMakeLists.txt"))) << text.error();
    EXPECT_LT(std::chrono::steady_clock::now() - started, 3s);
}

TEST(HttpFileReader, ClosedPortGivesAnErrorThatNamesTheUrl) {
    std::string root_url;
    {
        TestServer closed{""};
        root_url = closed.root_url();
    }

    const auto text = http_file_reader(root_url, 5s)("lib/CMakeLists.txt");

    ASSERT_FALSE(text.has_value());
    EXPECT_TRUE(names(text.error(), next_to_root(root_url, "lib/CMakeLists.txt"))) << text.error();
}

}  // namespace
}  // namespace agentic_cmake::loader
