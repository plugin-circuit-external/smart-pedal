/*
  ==============================================================================

    This file was auto-generated!

    It contains the basic framework code for a JUCE plugin processor.

  ==============================================================================
*/

#include "PluginProcessor.h"
#if ! SMARTPEDAL_HEADLESS // the plugin without its editor
 #include "PluginEditor.h"
#endif

//==============================================================================
SmartPedalAudioProcessor::SmartPedalAudioProcessor()
#ifndef JucePlugin_PreferredChannelConfigurations
    : AudioProcessor(BusesProperties()
#if ! JucePlugin_IsMidiEffect
#if ! JucePlugin_IsSynth
        .withInput("Input", AudioChannelSet::stereo(), true)
#endif
        .withOutput("Output", AudioChannelSet::stereo(), true)
#endif
    ),
    waveNet(1, 1, 1, 1, "linear", { 1 }),
    treeState(*this, nullptr, "PARAMETER", { std::make_unique<AudioParameterFloat>(GAIN_ID, GAIN_NAME, NormalisableRange<float>(0.0f, 1.0f, 0.01f), 0.5f),
                        std::make_unique<AudioParameterFloat>(MASTER_ID, MASTER_NAME, NormalisableRange<float>(0.0f, 1.0f, 0.01f), 0.5) })

    
#endif
{
    driveParam = treeState.getRawParameterValue (GAIN_ID);
    masterParam = treeState.getRawParameterValue (MASTER_ID);

   #if SMARTPEDAL_BUNDLED_MODELS
    loadModel ("bluesJR_clean.json", getBundledModel ("bluesJR_clean.json"));
   #endif
}

SmartPedalAudioProcessor::~SmartPedalAudioProcessor()
{
}

//==============================================================================
const String SmartPedalAudioProcessor::getName() const
{
    return JucePlugin_Name;
}

bool SmartPedalAudioProcessor::acceptsMidi() const
{
   #if JucePlugin_WantsMidiInput
    return true;
   #else
    return false;
   #endif
}

bool SmartPedalAudioProcessor::producesMidi() const
{
   #if JucePlugin_ProducesMidiOutput
    return true;
   #else
    return false;
   #endif
}

bool SmartPedalAudioProcessor::isMidiEffect() const
{
   #if JucePlugin_IsMidiEffect
    return true;
   #else
    return false;
   #endif
}

double SmartPedalAudioProcessor::getTailLengthSeconds() const
{
    return 0.0;
}

int SmartPedalAudioProcessor::getNumPrograms()
{
    return 1;   // NB: some hosts don't cope very well if you tell them there are 0 programs,
                // so this should be at least 1, even if you're not really implementing programs.
}

int SmartPedalAudioProcessor::getCurrentProgram()
{
    return 0;
}

void SmartPedalAudioProcessor::setCurrentProgram (int index)
{
}

const String SmartPedalAudioProcessor::getProgramName (int index)
{
    return {};
}

void SmartPedalAudioProcessor::changeProgramName (int index, const String& newName)
{
}

//==============================================================================
void SmartPedalAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    // Use this method as the place to do any pre-playback
    // initialisation that you need..
    waveNet.prepareToPlay(samplesPerBlock);
    reset();

}

void SmartPedalAudioProcessor::reset()
{
    // Not at once: a model may be on its way in from the message thread
    needsReset = true;
}

void SmartPedalAudioProcessor::clearAll()
{
    waveNet.reset();
}

void SmartPedalAudioProcessor::releaseResources()
{
    // When playback stops, you can use this as an opportunity to free up any
    // spare memory, etc.
}

#ifndef JucePlugin_PreferredChannelConfigurations
bool SmartPedalAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
  #if JucePlugin_IsMidiEffect
    ignoreUnused (layouts);
    return true;
  #else
    // This is the place where you check if the layout is supported.
    // In this template code we only support mono or stereo.
    if (layouts.getMainOutputChannelSet() != AudioChannelSet::mono()
     && layouts.getMainOutputChannelSet() != AudioChannelSet::stereo())
        return false;

    // This checks if the input layout matches the output layout
   #if ! JucePlugin_IsSynth
    if (layouts.getMainOutputChannelSet() != layouts.getMainInputChannelSet())
        return false;
   #endif

    return true;
  #endif
}
#endif


void SmartPedalAudioProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer& midiMessages)
{
    ScopedNoDenormals noDenormals;

    if (needsReset.exchange(false))
        clearAll();

    auto driveValue = static_cast<float> (driveParam->load());
    auto masterValue = static_cast<float> (masterParam->load());

    // Setup Audio Data
    const int numSamples = buffer.getNumSamples();

    // What is no number becomes 0, and more than +40 dBFS is no signal either: it would ring for seconds
    for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
    {
        auto* input = buffer.getWritePointer(ch);
        for (int i = 0; i < numSamples; ++i)
            input[i] = std::isfinite(input[i]) ? jlimit(-100.0f, 100.0f, input[i]) : 0.0f;
    }
    const int numInputChannels = getTotalNumInputChannels();

    // Overdrive Pedal ================================================================== 
    if (fw_state == 1) {
        
        if (conditioned == false) {
            // Apply ramped changes for gain smoothing
            if (driveValue == previousDriveValue)
            {
                buffer.applyGain(driveValue*20.0);
            }
             else {
                buffer.applyGainRamp(0, (int) buffer.getNumSamples(), previousDriveValue * 20.0, driveValue * 20.0);
                previousDriveValue = driveValue;
            }
        } else {
            buffer.applyGain(10.0); // Apply default boost to help sound
            float* chanBuffer1 = buffer.getWritePointer(1);

            // Check for parameter changes for smoothing calculations
            if (driveValue != previousDriveValue) {
                steppedValue1 = (driveValue - previousDriveValue) / numSamples;
                for (int i = 0; i < buffer.getNumSamples(); i++)
                {
                    chanBuffer1[i] = previousDriveValue + (i + 1) * steppedValue1;
                }
                previousDriveValue = driveValue;
            } else {
                for (int i = 0; i < buffer.getNumSamples(); i++)
                {
                    chanBuffer1[i] = driveValue;
                }
            }
        }

        waveNet.process(buffer.getArrayOfReadPointers(), buffer.getArrayOfWritePointers(),
            buffer.getNumSamples());
        
        // Master Volume 
        // Apply ramped changes for gain smoothing
        if (masterValue == previousMasterValue)
        {
            buffer.applyGain(masterValue);
        }
        else {
            buffer.applyGainRamp(0, (int) buffer.getNumSamples(), previousMasterValue, masterValue);
            previousMasterValue = masterValue;
        }
    }

    for (int ch = 1; ch < buffer.getNumChannels(); ++ch)
        buffer.copyFrom(ch, 0, buffer, 0, 0, buffer.getNumSamples());

    // An output that is no number would stay in the filters and networks for good
    float sum = 0.0f;
    for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
        for (int i = 0; i < numSamples; ++i)
            sum += std::abs(buffer.getSample(ch, i));
    if (! std::isfinite(sum)) {
        buffer.clear();
        clearAll();
    }
}

//==============================================================================
bool SmartPedalAudioProcessor::hasEditor() const
{
   #if SMARTPEDAL_HEADLESS
    return false;
   #else
    return true;
   #endif
}

AudioProcessorEditor* SmartPedalAudioProcessor::createEditor()
{
   #if SMARTPEDAL_HEADLESS
    return nullptr;
   #else
    return new SmartPedalAudioProcessorEditor (*this);
   #endif
}

//==============================================================================
void SmartPedalAudioProcessor::getStateInformation (MemoryBlock& destData)
{
    // You should use this method to store your parameters in the memory block.
    // You could do that either as raw data, or use the XML or ValueTree classes
    // as intermediaries to make it easy to save and load complex data.
    
    auto state = treeState.copyState();
    std::unique_ptr<XmlElement> xml (state.createXml());
    xml->setAttribute ("fw_state", fw_state);
    xml->setAttribute("folder", folder.getFullPathName().toStdString());
    xml->setAttribute("saved_model", saved_model.getFullPathName().toStdString());
    xml->setAttribute("current_model_index", current_model_index);

    // The file may be gone when the session is opened again, or be on another computer
    if (model_json.isNotEmpty() && getBundledModel (saved_model.getFileName()) != model_json)
    {
        if (model_data.isEmpty())
        {
            MemoryOutputStream compressed;
            GZIPCompressorOutputStream (compressed).write (model_json.toRawUTF8(), model_json.getNumBytesAsUTF8());
            model_data = Base64::toBase64 (compressed.getData(), compressed.getDataSize());
        }
        xml->setAttribute ("model_data", model_data);
    }
    copyXmlToBinary (*xml, destData);

}

void SmartPedalAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    // You should use this method to restore your parameters from this memory block,
    // whose contents will have been created by the getStateInformation() call.

    std::unique_ptr<juce::XmlElement> xmlState (getXmlFromBinary (data, sizeInBytes));

    if (xmlState.get() != nullptr)
    {
        if (xmlState->hasTagName (treeState.state.getType()))
        {
            const auto data = xmlState->getStringAttribute ("model_data");
            xmlState->removeAttribute ("model_data");

            // A value that is no number would stay in the filters: such a parameter gets its default
            for (auto* parameter = xmlState->getFirstChildElement(); parameter != nullptr;)
            {
                auto* next = parameter->getNextElement();
                if (! std::isfinite ((float) parameter->getDoubleAttribute ("value")))
                    xmlState->removeChildElement (parameter, true);
                parameter = next;
            }
            treeState.replaceState (juce::ValueTree::fromXml (*xmlState));
            fw_state = xmlState->getBoolAttribute ("fw_state");
            current_model_index = xmlState->getIntAttribute("current_model_index");
            if (const auto path = xmlState->getStringAttribute("folder"); File::isAbsolutePath (path) && File (path).isDirectory())
                folder = path;
            loadSavedModel (xmlState->getStringAttribute ("saved_model"), data);

           #if ! SMARTPEDAL_HEADLESS
            if (auto* editor = dynamic_cast<SmartPedalAudioProcessorEditor*> (getActiveEditor()))
                editor->resetImages();
            if (auto* editor = dynamic_cast<SmartPedalAudioProcessorEditor*> (getActiveEditor()))
                editor->loadFromFolder();
           #endif
        }
    }
}


bool SmartPedalAudioProcessor::loadConfig(File configFile)
{
    if (! loadModel(configFile.getFileName(), configFile.loadFileAsString()))
        return false;

    saved_model = configFile;
    return true;
}

bool SmartPedalAudioProcessor::loadModel(const String& fileName, const String& json)
{
    if (json == model_json && json.isNotEmpty())
    {
        saved_model = folder.getChildFile (fileName);
        return true;
    }

    // Everything that takes time happens in a new network, while the old one may still be playing
    WaveNetLoader loader(json);
    if (! loader.isValid())
        return false;

    WaveNet newWaveNet(1, 1, 1, 1, "linear", { 1 });
    newWaveNet.prepareToPlay(getBlockSize());
    newWaveNet.setParams(loader.inputChannels, loader.outputChannels, loader.numChannels, loader.filterWidth, loader.activation,
        loader.dilations);
    loader.loadVariables(newWaveNet);

    this->suspendProcessing(true);
    std::swap(waveNet, newWaveNet);
    conditioned = loader.inputChannels > 1;
    this->suspendProcessing(false);

    saved_model = folder.getChildFile (fileName);
    model_json = json;
    model_data.clear();
    return true;
}

String SmartPedalAudioProcessor::getBundledModel(const String& fileName)
{
   #if SMARTPEDAL_BUNDLED_MODELS
    if (fileName == "bluesJR_clean.json")   return String::fromUTF8 (BinaryData::bluesJR_clean_json, BinaryData::bluesJR_clean_jsonSize);
    if (fileName == "bluesJr_fullD2.json")  return String::fromUTF8 (BinaryData::bluesJr_fullD2_json, BinaryData::bluesJr_fullD2_jsonSize);
    if (fileName == "ts9_fullD.json")       return String::fromUTF8 (BinaryData::ts9_fullD_json, BinaryData::ts9_fullD_jsonSize);
   #endif
    return {};
}


void SmartPedalAudioProcessor::loadSavedModel (const String& path, const String& data)
{
    // Of a path from any system
    auto fileName = path.substring (path.lastIndexOfAnyOf ("/\\") + 1).trimCharactersAtStart ("~.");
    if (! fileName.endsWithIgnoreCase (".json"))
        fileName = "Model.json";

    if (data.isNotEmpty())
    {
        MemoryOutputStream compressed;
        if (Base64::convertFromBase64 (compressed, data))
        {
            MemoryInputStream input (compressed.getData(), compressed.getDataSize(), false);
            GZIPDecompressorInputStream decompressed (&input, false);
            MemoryBlock json;
            decompressed.readIntoMemoryBlock (json, 1 << 24);
            if (loadModel (fileName, json.toString()))
                return;
        }
    }

    if (File::isAbsolutePath (path) && File (path).existsAsFile() && loadConfig (path))
        return;

   #if SMARTPEDAL_BUNDLED_MODELS
    if (! loadModel (fileName, getBundledModel (fileName)))
        loadModel ("bluesJR_clean.json", getBundledModel ("bluesJR_clean.json"));
   #endif
}

//==============================================================================
// This creates new instances of the plugin..
AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new SmartPedalAudioProcessor();
}
