#pragma once

#include <juce_gui_extra/juce_gui_extra.h>
#include <algorithm>
#include <array>
#include <cstddef>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

// The files the plugin's window can load, by address (PluginEditor.cpp gives JUCE resource()).
//
// - The capsule's ui/ folder is the page: ui/images/dial.png is at /images/dial.png.
// - The framework's files (source/ui/) are always at /plugin/: /plugin/plugin.js.
// - A capsule with no ui/index.html uses the framework's page, so there the framework's files
//   answer at / as well, after the capsule's own.
namespace page
{
// One embedded folder: JUCE's binary data, and each file's path (source/ui/PageFiles.cmake).
struct Folder
{
    std::span<const char* const> paths;
    const char* const* resourceNames;
    const char* (*get) (const char*, int&);

    std::optional<std::span<const std::byte>> find (const juce::String& path) const
    {
        for (std::size_t i = 0; i < paths.size(); ++i)
        {
            if (path != juce::CharPointer_UTF8 (paths[i]))
                continue;
            int size = 0;
            const auto* data = get (resourceNames[i], size);
            if (data == nullptr)
                return std::nullopt;
            return std::span { reinterpret_cast<const std::byte*> (data), static_cast<std::size_t> (size) };
        }
        return std::nullopt;
    }
};

inline const char* mimeType (const juce::String& path)
{
    struct Type { const char* extension; const char* mime; };
    static constexpr Type types[] {
        { ".html", "text/html; charset=utf-8" },
        { ".css", "text/css; charset=utf-8" },
        { ".js", "text/javascript; charset=utf-8" },
        { ".mjs", "text/javascript; charset=utf-8" },
        { ".json", "application/json; charset=utf-8" },
        { ".txt", "text/plain; charset=utf-8" },
        { ".svg", "image/svg+xml; charset=utf-8" },
        { ".png", "image/png" },
        { ".jpg", "image/jpeg" },
        { ".jpeg", "image/jpeg" },
        { ".gif", "image/gif" },
        { ".webp", "image/webp" },
        { ".avif", "image/avif" },
        { ".woff2", "font/woff2" },
        { ".woff", "font/woff" },
        { ".ttf", "font/ttf" },
        { ".otf", "font/otf" },
        { ".wasm", "application/wasm" },
    };
    for (const auto& type : types)
        if (path.endsWithIgnoreCase (type.extension))
            return type.mime;
    return "application/octet-stream";
}

struct File
{
    std::span<const std::byte> data;
    const char* mime;

    // The bytes to send. An HTML page starts with a UTF-8 byte order mark: JUCE on Linux doesn't
    // pass the type on to WebKitGTK, which then reads the page as Windows-1252, whatever its
    // <meta charset> says, and every dash and degree sign comes out wrong.
    std::vector<std::byte> bytes() const
    {
        static constexpr std::array mark { std::byte { 0xef }, std::byte { 0xbb }, std::byte { 0xbf } };
        std::vector<std::byte> out;
        if (std::string_view (mime).starts_with ("text/html") && !std::ranges::equal (data.first (std::min (data.size(), mark.size())), mark))
            out.assign (mark.begin(), mark.end());
        out.insert (out.end(), data.begin(), data.end());
        return out;
    }
};

// The file at `address`, as a browser asks for it: "/", "/images/dial.png", "/a%20b.png?v=2".
inline std::optional<File> find (const juce::String& address, const Folder& capsule, const Folder& framework)
{
    auto path = address.upToFirstOccurrenceOf ("?", false, false).upToFirstOccurrenceOf ("#", false, false);
    path = path.trimCharactersAtStart ("/");
    if (path.isEmpty())
        path = "index.html";

    const auto look = [&] (const juce::String& name) -> std::optional<File> {
        std::optional<std::span<const std::byte>> data;
        if (name.startsWith ("plugin/"))
            data = framework.find (name.fromFirstOccurrenceOf ("plugin/", false, false));
        else if (data = capsule.find (name); !data && !capsule.find ("index.html"))
            data = framework.find (name);
        return data ? std::optional (File { *data, mimeType (name) }) : std::nullopt;
    };
    if (auto file = look (path))
        return file;
    // Some platforms hand over the address still escaped. A + is a plain + in a path.
    return look (juce::URL::removeEscapeChars (path.replace ("+", "%2B")));
}
}
