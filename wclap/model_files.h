// The user's models in the page: one folder in memory, which FileSync copies to the module.
#pragma once

#include <juce_core/juce_core.h>

#include <functional>

namespace model_files
{
/** The page and the module use the same path, only the page has a file system there. */
inline juce::File getFolder() { return juce::File ("/models"); }

/** Files with these contents: the one that is there already, or a new one that replaces none. */
inline juce::File addOne (const juce::String& wantedName, const juce::String& json, const juce::File& folder)
{
    // Hosts and browsers don't agree on dots and tildes at the start, and most file systems end at 255 bytes
    auto name = juce::File::createLegalFileName (wantedName.trim()).trimCharactersAtStart ("~. ");
    while (name.getNumBytesAsUTF8() > 200)
        name = name.dropLastCharacters (1);
    name = name.trimEnd();
    if (name.isEmpty())
        name = "Model";

    for (int number = 1;; ++number)
    {
        const auto file = folder.getChildFile ((number == 1 ? name : name + " " + juce::String (number)) + ".json");
        if (! file.exists())
            return file.replaceWithData (json.toRawUTF8(), json.getNumBytesAsUTF8()) ? file : juce::File();
        if (file.loadFileAsString() == json)
            return file;
    }
}

/** Copies the models among the files into the folder and returns the first of them, or a file that doesn't exist. */
inline juce::File add (const juce::Array<juce::File>& files, const juce::File& folder, const std::function<bool (const juce::String&)>& isModel)
{
    juce::File first;
    for (const auto& file : files)
    {
        const auto json = file.loadFileAsString();
        if (! isModel (json))
            continue;
        const auto added = addOne (file.getFileNameWithoutExtension(), json, folder);
        if (first == juce::File())
            first = added;
    }
    return first;
}
} // namespace model_files
