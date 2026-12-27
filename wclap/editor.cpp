/*
    SmartPedal's editor as ui.wasm.

    The original editor runs on the original's processor, which never plays here. The foot switch and the model aren't parameters and
    the original tells nobody about them: this file compares them and sends them to the module. The models are files in a folder
    in memory: those that come with the plugin, those the module has kept, and the one of a loaded state.

    The exports at the end are called from webclap-ui.js.
*/

#include <emscripten.h>

#include <wclap_juce/editor.h>
#include <wclap_juce/editor_bridge.h>

#include "PluginEditor.h"
#include "PluginProcessor.h"
#include "WebFonts.h"
#include "sync.h"

EM_JS (void, wclap_js_send, (const void* data, int size), {
    const host = Module["webclapHost"];
    if (host && host.send)
        host.send (HEAPU8.slice (data, data + size));
});

namespace
{
using namespace smart_pedal_sync;

void sendToHost (const void* data, size_t size) { wclap_js_send (data, (int) size); }

/** JUCE's menus lie over the box they belong to, with arrows to scroll: this one hangs below it. */
struct BoxesWithMenusBelow final : juce::LookAndFeel_V4
{
    juce::PopupMenu::Options getOptionsForComboBoxPopupMenu (juce::ComboBox& box, juce::Label& label) override
    {
        return juce::PopupMenu::Options()
            .withTargetComponent (&box)
            .withInitiallySelectedItem (box.getSelectedId())
            .withMinimumWidth (box.getWidth())
            .withMaximumNumColumns (1)
            .withStandardItemHeight (label.getHeight());
    }
};

struct App final
{
    explicit App (double ratio) : pixelRatio (ratio) {}

    ~App() { juce::LookAndFeel::setDefaultLookAndFeel (nullptr); }

    void start()
    {
        juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);

        files.getRoot().createDirectory();
        for (const auto* name : { "bluesJR_clean.json", "bluesJr_fullD2.json", "ts9_fullD.json" })
            files.getRoot().getChildFile (name).replaceWithText (SmartPedalAudioProcessor::getBundledModel (name), false, false, nullptr);
        files.setShipped();

        processor = std::make_unique<SmartPedalAudioProcessor>();
        processor->folder = files.getRoot();
        processor->saved_model = files.getRoot().getChildFile (processor->saved_model.getFileName());

        bridge = std::make_unique<juce::webclap::ProcessorBridge> (*processor, sendToHost);
        bridge->onRemoteState = [this] { stateLoaded = true; };
        bridge->onPluginFrame = [this] (auto type, const auto* payload, auto size)
        {
            if (type == kFile)
                files.receive (payload, size);
            else if (type == kFiles)
                haveFiles = stateLoaded = true;
        };
        bridge->sendHello();
    }

    int frame (double timeMs)
    {
        if (startTime < 0)
            startTime = timeMs;

        // Without an answer from the module after a second, it shows the defaults
        if (! haveFiles && editor == nullptr && timeMs - startTime > 1000.0)
            haveFiles = stateLoaded = true;
        if (haveFiles && std::exchange (stateLoaded, false))
            showState();

        const auto changed = juce::webclap::tick (timeMs);

        if (editor != nullptr)
            sendChanges();
        bridge->flush();
        return changed ? (int) juce::webclap::getDirtyRects().size() : 0;
    }

    std::unique_ptr<SmartPedalAudioProcessor> processor;
    std::unique_ptr<juce::webclap::ProcessorBridge> bridge;
    std::unique_ptr<juce::AudioProcessorEditor> editor;
    double pixelRatio;

private:
    /** The module has this state already. Its model becomes a file, if the folder doesn't have it. */
    void showState()
    {
        knownModel = processor->saved_model.getFileName();
        knownSwitch = processor->fw_state != 0;
        const auto file = model_files::addOne (processor->saved_model.getFileNameWithoutExtension(), processor->model_json, files.getRoot());
        if (file != juce::File())
            processor->saved_model = file;

        if (editor == nullptr)
            createEditor();
        else
            static_cast<SmartPedalAudioProcessorEditor&> (*editor).loadFromFolder();
        editor->repaint();
    }

    void createEditor()
    {
        editor.reset (processor->createEditorIfNeeded());
        editor->setTopLeftPosition (0, 0);
        juce::webclap::setDesktop (editor->getWidth(), editor->getHeight(), pixelRatio);

        editor->addToDesktop (0);
        editor->setVisible (true);
        bridge->sendResize (editor->getWidth(), editor->getHeight());
    }

    void sendChanges()
    {
        if (const auto isOn = processor->fw_state != 0; isOn != knownSwitch)
        {
            knownSwitch = isOn;
            const juce::uint8 byte = isOn ? 1 : 0;
            bridge->sendPluginFrame (kSwitch, &byte, 1);
        }

        // The file first, then its name
        if (const auto name = processor->saved_model.getFileName(); name != knownModel)
        {
            const auto isSent = files.sendChanges ([&] (const auto& frame)
                                                   { bridge->sendPluginFrame (kFile, frame.data(), frame.size()); },
                                                   4 << 20);
            if (isSent)
            {
                knownModel = name;
                bridge->sendPluginFrame (kModel, name.toRawUTF8(), name.getNumBytesAsUTF8());
            }
        }
    }

    BoxesWithMenusBelow lookAndFeel;
    wclap_juce::FileSync files { model_files::getFolder() };
    juce::String knownModel;
    bool knownSwitch = true, haveFiles = false, stateLoaded = false;
    double startTime = -1.0;
};

std::unique_ptr<juce::ScopedJuceInitialiser_GUI> juceInitialiser;
App* app = nullptr;
} // namespace

extern "C"
{
    EMSCRIPTEN_KEEPALIVE void wclap_ui_set_screen (int width, int height)
    {
        juce::webclap::setScreenSize (width, height);
    }

    EMSCRIPTEN_KEEPALIVE int wclap_ui_init (double pixelRatio)
    {
        if (app != nullptr)
            return 1;

        juce::webclap::registerFont (WebFonts::DejaVuSans_ttf, (size_t) WebFonts::DejaVuSans_ttfSize, true);
        juce::webclap::registerFont (WebFonts::DejaVuSansBold_ttf, (size_t) WebFonts::DejaVuSansBold_ttfSize);
        juce::webclap::setDesktop (16, 16, pixelRatio);

        juceInitialiser = std::make_unique<juce::ScopedJuceInitialiser_GUI>();
        app = new App (pixelRatio);
        app->start();
        return 1;
    }

    /** Returns the number of dirty rectangles to copy to the canvas. */
    EMSCRIPTEN_KEEPALIVE int wclap_ui_frame (double timeMs) { return app != nullptr ? app->frame (timeMs) : 0; }

    EMSCRIPTEN_KEEPALIVE void wclap_ui_set_desktop (int width, int height, double pixelRatio)
    {
        if (app != nullptr)
            app->pixelRatio = pixelRatio;

        juce::webclap::setDesktop (width, height, pixelRatio);
    }

    EMSCRIPTEN_KEEPALIVE const uint8_t* wclap_ui_framebuffer() { return juce::webclap::getFramebuffer(); }
    EMSCRIPTEN_KEEPALIVE int wclap_ui_framebuffer_width() { return juce::webclap::getFramebufferWidth(); }
    EMSCRIPTEN_KEEPALIVE int wclap_ui_framebuffer_height() { return juce::webclap::getFramebufferHeight(); }

    /** x, y, width, height per rectangle, physical pixels. */
    EMSCRIPTEN_KEEPALIVE const int* wclap_ui_dirty_rects()
    {
        return reinterpret_cast<const int*> (juce::webclap::getDirtyRects().data());
    }

    EMSCRIPTEN_KEEPALIVE void wclap_ui_mouse (int type, float x, float y, int buttons, int modifiers)
    {
        juce::webclap::mouse ((juce::webclap::MouseEventType) type, x, y, buttons, modifiers);
    }

    EMSCRIPTEN_KEEPALIVE int wclap_ui_wheel (float x, float y, float deltaX, float deltaY, int isSmooth, int modifiers)
    {
        return juce::webclap::wheel (x, y, deltaX, deltaY, isSmooth != 0, modifiers) ? 1 : 0;
    }

    EMSCRIPTEN_KEEPALIVE int wclap_ui_key (int isDown, int keyCode, int textCharacter, int modifiers)
    {
        return juce::webclap::key (isDown != 0, keyCode, (juce::juce_wchar) textCharacter, modifiers) ? 1 : 0;
    }

    EMSCRIPTEN_KEEPALIVE void wclap_ui_focus (int hasFocus) { juce::webclap::focus (hasFocus != 0); }

    EMSCRIPTEN_KEEPALIVE void wclap_ui_clipboard (const char* utf8)
    {
        juce::webclap::setClipboardText (juce::String::fromUTF8 (utf8));
    }

    /** A protocol frame from the DSP side (relayed by the host). */
    EMSCRIPTEN_KEEPALIVE void wclap_ui_receive (const uint8_t* data, int size)
    {
        if (app != nullptr)
            app->bridge->receive (data, (size_t) size);
    }

    /** Parameter list as JSON, for test hosts that have no DSP module to ask. Not part of the protocol. */
    EMSCRIPTEN_KEEPALIVE const char* wclap_ui_describe()
    {
        static std::string json;

        if (app == nullptr)
            return "[]";

        juce::Array<juce::var> list;

        for (auto* parameter : app->processor->juce::AudioProcessor::getParameters())
        {
            auto* object = new juce::DynamicObject();
            object->setProperty ("id", (juce::int64) juce::webclap::ProcessorBridge::clapIdFor (*parameter));
            object->setProperty ("name", parameter->getName (64));
            object->setProperty ("value", parameter->getValue());
            object->setProperty ("text", parameter->getCurrentValueAsText());
            list.add (juce::var (object));
        }

        json = juce::JSON::toString (juce::var (list), true).toStdString();
        return json.c_str();
    }

    /** Display text for a normalised value, for the same test hosts. */
    EMSCRIPTEN_KEEPALIVE const char* wclap_ui_value_text (uint32_t clapId, double value)
    {
        static std::string text;

        if (app == nullptr)
            return "";

        if (auto* parameter = app->bridge->findParameter (clapId))
            text = parameter->getText ((float) value, 32).toStdString();
        else
            text.clear();

        return text.c_str();
    }
}
