#include "loader/remote_url.h"

#include <algorithm>
#include <optional>
#include <ranges>
#include <span>
#include <vector>

namespace agentic_cmake::loader {
namespace {

constexpr std::string_view RootFile = "CMakeLists.txt";

struct SplitUrl {
    std::string_view host;
    std::vector<std::string_view> segments;
};

std::vector<std::string_view> split_path(std::string_view path) {
    std::vector<std::string_view> segments;
    for (const auto segment : std::views::split(path, '/')) {
        if (!segment.empty()) {
            segments.emplace_back(segment.begin(), segment.end());
        }
    }
    return segments;
}

std::optional<SplitUrl> split_url(std::string_view url) {
    const auto scheme_end = url.find("://");
    if (scheme_end == std::string_view::npos) {
        return std::nullopt;
    }
    auto rest = url.substr(scheme_end + 3);
    rest = rest.substr(0, rest.find_first_of("?#"));
    const auto host_end = rest.find('/');
    const auto host = rest.substr(0, host_end);
    const auto path = host_end == std::string_view::npos ? std::string_view{} : rest.substr(host_end);
    return SplitUrl{host, split_path(path)};
}

std::string join(std::span<const std::string_view> segments) {
    std::string joined;
    for (const auto segment : segments) {
        joined.append(joined.empty() ? "" : "/").append(segment);
    }
    return joined;
}

// The part of the raw URL after the repository: "<ref>/<folder>/CMakeLists.txt", where `page` is
// empty (the repository page), "tree/<ref>/<folder>" or "blob/<ref>/<file>".
std::string raw_file_path(std::span<const std::string_view> page) {
    if (page.size() >= 2 && page[0] == "blob") {
        return join(page.subspan(1));
    }
    if (page.size() >= 2 && page[0] == "tree") {
        return join(page.subspan(1)) + '/' + std::string{RootFile};
    }
    return "HEAD/" + std::string{RootFile};
}

std::string_view without_git_suffix(std::string_view repository) {
    return repository.ends_with(".git") ? repository.substr(0, repository.size() - 4) : repository;
}

std::optional<std::string> github_raw_url(const SplitUrl& url) {
    if ((url.host != "github.com" && url.host != "www.github.com") || url.segments.size() < 2) {
        return std::nullopt;
    }
    const std::span<const std::string_view> segments{url.segments};
    return "https://raw.githubusercontent.com/" + std::string{segments[0]} + '/' +
           std::string{without_git_suffix(segments[1])} + '/' + raw_file_path(segments.subspan(2));
}

std::optional<std::string> gitlab_raw_url(const SplitUrl& url) {
    if ((url.host != "gitlab.com" && url.host != "www.gitlab.com") || url.segments.size() < 2) {
        return std::nullopt;
    }
    const std::span<const std::string_view> segments{url.segments};
    const auto dash = std::ranges::find(segments, std::string_view{"-"});
    std::vector project(segments.begin(), dash);
    if (project.empty()) {
        return std::nullopt;
    }
    project.back() = without_git_suffix(project.back());
    const auto page = dash == segments.end() ? std::span<const std::string_view>{} : std::span{dash + 1, segments.end()};
    return "https://gitlab.com/" + join(project) + "/-/raw/" + raw_file_path(page);
}

}  // namespace

std::string root_cmakelists_url(std::string_view url) {
    if (const auto split = split_url(url)) {
        if (auto raw = github_raw_url(*split)) {
            return *raw;
        }
        if (auto raw = gitlab_raw_url(*split)) {
            return *raw;
        }
    }
    if (url.ends_with(RootFile)) {
        return std::string{url};
    }
    return std::string{url} + (url.ends_with('/') ? "" : "/") + std::string{RootFile};
}

std::expected<std::string, std::string> file_url(std::string_view root_url, std::string_view relative_path) {
    const auto leaves_root = [&] {
        return std::unexpected{"The path " + std::string{relative_path} + " leaves the project root"};
    };
    if (relative_path.starts_with('/')) {
        return leaves_root();
    }
    std::vector<std::string_view> segments;
    for (const auto segment : split_path(relative_path)) {
        if (segment == "..") {
            if (segments.empty()) {
                return leaves_root();
            }
            segments.pop_back();
        } else if (segment != ".") {
            segments.push_back(segment);
        }
    }
    const auto folder = root_url.substr(0, root_url.rfind('/') + 1);
    return std::string{folder} + join(segments);
}

}  // namespace agentic_cmake::loader
