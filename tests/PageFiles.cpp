// The files the plugin's window can load (source/PageFiles.h): a capsule's own page with its
// folders, the framework's files beside it, and the page this build really has.

#include <PageFiles.h>
#include <CapsulePage.h>
#include <CapsulePagePaths.h>
#include <PluginUI.h>
#include <PluginUIPaths.h>
#include <TestPage.h>
#include <TestPagePaths.h>
#include <catch2/catch_test_macros.hpp>

namespace
{
const page::Folder capsulePage { CapsulePage::paths, CapsulePage::namedResourceList, CapsulePage::getNamedResource };
const page::Folder framework { PluginUI::paths, PluginUI::namedResourceList, PluginUI::getNamedResource };
const page::Folder ownPage { TestPage::paths, TestPage::namedResourceList, TestPage::getNamedResource };

const auto tests = juce::File (__FILE__).getParentDirectory();

juce::String text (const std::optional<page::File>& file)
{
    return file ? juce::String::fromUTF8 (reinterpret_cast<const char*> (file->data.data()), static_cast<int> (file->data.size())) : "(none)";
}

// Every path names its own file: JUCE's list and ours are in the same order.
void checkNames (std::span<const char* const> paths, const char* const* originals, int count)
{
    REQUIRE (static_cast<int> (paths.size()) == count);
    for (std::size_t i = 0; i < paths.size(); ++i)
        CHECK (juce::String (paths[i]).fromLastOccurrenceOf ("/", false, false) == originals[i]);
}
}

TEST_CASE ("Page files: each path goes with its own data", "[ui][page]")
{
    checkNames (CapsulePage::paths, CapsulePage::originalFilenames, CapsulePage::namedResourceListSize);
    checkNames (PluginUI::paths, PluginUI::originalFilenames, PluginUI::namedResourceListSize);
    checkNames (TestPage::paths, TestPage::originalFilenames, TestPage::namedResourceListSize);
}

TEST_CASE ("Page files: a capsule's own page is served whole, folders, images and fonts", "[ui][page]")
{
    const auto folder = tests.getChildFile ("page");
    for (const auto* path : TestPage::paths)
    {
        INFO (path);
        const auto file = page::find ("/" + juce::String (path), ownPage, framework);
        REQUIRE (file);
        CHECK (text (file) == folder.getChildFile (path).loadFileAsString());
    }
    CHECK (text (page::find ("/", ownPage, framework)) == folder.getChildFile ("index.html").loadFileAsString());

    // The same file name in two folders is two files.
    CHECK (text (page::find ("/images/dial.svg", ownPage, framework)) != text (page::find ("/skins/dark/dial.svg", ownPage, framework)));

    CHECK (juce::String (page::find ("/", ownPage, framework)->mime) == "text/html; charset=utf-8");
    CHECK (juce::String (page::find ("/images/dial.svg", ownPage, framework)->mime) == "image/svg+xml; charset=utf-8");
    CHECK (juce::String (page::find ("/fonts/test.woff2", ownPage, framework)->mime) == "font/woff2");
}

TEST_CASE ("Page files: an HTML page is sent as UTF-8, marked once; other files as they are", "[ui][page]")
{
    const auto html = page::find ("/", ownPage, framework);
    const auto sent = html->bytes();
    REQUIRE (sent.size() == html->data.size() + 3);
    CHECK ((sent[0] == std::byte { 0xef }));   // in brackets: some builds of Catch2 can't print a byte
    CHECK ((page::File { sent, html->mime }.bytes() == sent));
    const auto font = page::find ("/fonts/test.woff2", ownPage, framework);
    CHECK (font->bytes().size() == font->data.size());
}

TEST_CASE ("Page files: addresses are read as a browser writes them", "[ui][page]")
{
    CHECK (page::find ("/images/two%20words.svg", ownPage, framework));
    CHECK (page::find ("/images/two words.svg", ownPage, framework));
    CHECK (page::find ("/images/dial.svg?v=2", ownPage, framework));
    CHECK_FALSE (page::find ("/images/missing.svg", ownPage, framework));
    CHECK_FALSE (page::find ("/dial.svg", ownPage, framework));
}

TEST_CASE ("Page files: the framework is at /plugin/, and at / only for a capsule with no page", "[ui][page]")
{
    for (const auto* name : { "plugin.js", "page-link.js", "index.js", "midi.js", "midi.css", "rotary.js" })
    {
        INFO (name);
        CHECK (page::find ("/plugin/" + juce::String (name), ownPage, framework));
        CHECK_FALSE (page::find ("/" + juce::String (name), ownPage, framework));
    }

    // A folder with no index.html: the framework's page, with the capsule's files beside it.
    static constexpr const char* paths[] { "fonts/test.woff2" };
    const char* names[] { TestPage::namedResourceList[0] };
    const page::Folder controlsOnly { paths, names, TestPage::getNamedResource };
    CHECK (text (page::find ("/", controlsOnly, framework)).contains ("./app.js"));
    CHECK (page::find ("/app.js", controlsOnly, framework));
    CHECK (page::find ("/fonts/test.woff2", controlsOnly, framework));
    CHECK (page::find ("/plugin/plugin.js", controlsOnly, framework));
}

TEST_CASE ("Page files: this plugin's page opens, linked to the plugin", "[ui][page]")
{
    const auto index = text (page::find ("/", capsulePage, framework));
    CHECK ((index.contains ("plugin/plugin.js") || index.contains ("./app.js")));
    if (index.contains ("./app.js"))
        CHECK (page::find ("/capsule.js", capsulePage, framework));
}
