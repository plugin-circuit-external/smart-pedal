/*
  ==============================================================================

    WaveNetLoader.cpp
    Created: 3 Feb 2019 8:55:31pm
    Author:  Eero-Pekka Damskägg

    Modified by keyth72

  ==============================================================================
*/

#include "WaveNetLoader.h"

namespace
{
    // The parser calls itself for every bracket: a file of nothing else would use up the stack
    bool isNestedTooDeep(const String& json)
    {
        int depth = 0;
        for (auto p = json.getCharPointer(); ! p.isEmpty();)
        {
            const auto c = p.getAndAdvance();
            if (c == '[' || c == '{')
            {
                if (++depth > 32)
                    return true;
            }
            else if (c == ']' || c == '}')
                --depth;
        }
        return false;
    }
}

WaveNetLoader::WaveNetLoader(const String& json)
{
    if (json.getNumBytesAsUTF8() < (1 << 24) && ! isNestedTooDeep(json))
        config = JSON::parse(json);

    numChannels = config["residual_channels"];
    inputChannels = config["input_channels"];
    outputChannels = config["output_channels"];
    filterWidth = config["filter_width"];
    activation = config["activation"].toString().toStdString();
    dilations = readDilations();
}

bool WaveNetLoader::isValid() const
{
    const auto isWithin = [] (int value, int low, int high) { return value >= low && value <= high; };
    if (! isWithin(numChannels, 1, 256) || ! isWithin(inputChannels, 1, 2) || outputChannels != 1 || ! isWithin(filterWidth, 1, 256)
        || ! isWithin((int) dilations.size(), 1, 256)
        || ! StringArray({ "tanh", "sigmoid", "relu", "softsign", "linear", "gated", "softgated" }).contains(String(activation)))
        return false;

    int64 numRemembered = 0;
    for (int dilation : dilations)
    {
        if (! isWithin(dilation, 1, 1 << 20))
            return false;
        numRemembered += (int64) dilation * filterWidth;
    }
    if (numRemembered > 1 << 20)
        return false;

    // Every weight once and of the right size
    auto* variables = config.getProperty("variables", var()).getArray();
    if (variables == nullptr)
        return false;

    const int numLayers = (int) dilations.size();
    const int convChannels = Activations::isGated(activation) ? 2 * numChannels : numChannels;
    StringArray found;
    for (auto& variable : *variables)
    {
        const int layer = variable["layer_idx"];
        const auto name = variable["name"].toString();
        auto* data = variable.getProperty("data", var()).getArray();
        if (data == nullptr || layer < -1 || layer > numLayers)
            return false;

        int expected = -1;
        if (layer == -1)
            expected = name == "W" ? inputChannels * numChannels : name == "b" ? numChannels : -1;
        else if (layer == numLayers)
            expected = name == "W" ? numChannels * numLayers * outputChannels : name == "b" ? outputChannels : -1;
        else
            expected = name == "W_conv" ? numChannels * convChannels * filterWidth : name == "b_conv" ? convChannels
                     : name == "W_out" ? numChannels * numChannels : name == "b_out" ? numChannels : -1;

        if (data->size() != expected || ! found.addIfNotAlreadyThere(String(layer) + name))
            return false;
        for (auto& value : *data)
        {
            // PedalNetRT writes numbers as strings
            const bool isNumber = value.isString() ? value.toString().containsAnyOf("0123456789") && value.toString().containsOnly("0123456789+-.eE")
                                                   : value.isDouble() || value.isInt() || value.isInt64();
            if (! isNumber || ! std::isfinite((float) value))
                return false;
        }
    }
    return found.size() == 4 * numLayers + 4;
}

std::vector<int> WaveNetLoader::readDilations()
{
    std::vector<int> newDilations;
    if (auto dilationsArray = config.getProperty("dilations", var()).getArray())
    {
        for (int dil : *dilationsArray)
            newDilations.push_back(dil);
    }
    return newDilations;
}

void WaveNetLoader::loadVariables(WaveNet &model)
{
    if (auto variablesArray = config.getProperty("variables", var()).getArray())
    {
        for (auto& variable : *variablesArray)
        {
            int layerIdx = variable["layer_idx"];
            std::string name = variable["name"].toString().toStdString();
            std::vector<float> data;
            if (auto dataArray = variable.getProperty("data", var()).getArray())
            {
                for (float value : *dataArray)
                    data.push_back(value);
            }
            model.setWeight(data, layerIdx, name);
        }
    }
}
