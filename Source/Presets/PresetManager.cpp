#include "PresetManager.h"

namespace Golda
{

PresetManager::PresetManager (juce::AudioProcessorValueTreeState& apvts,
                              std::function<void(std::function<void()>)> safeStateLoader)
    : valueTreeState (apvts),
      withStateLoadingGuard (std::move (safeStateLoader))
{
    getUserPresetsDirectory().createDirectory();
    refreshPresets();
}

juce::File PresetManager::getUserPresetsDirectory() const
{
    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
        .getChildFile ("Kal Sound")
        .getChildFile ("Golda Clip")
        .getChildFile ("Presets");
}

const std::vector<PresetManager::FactoryPresetData>& PresetManager::getFactoryPresets()
{
    static const std::vector<FactoryPresetData> kFactory = {
        // Name,                    In,    Out,   Link,  Ceil,  Knee,  Trans,  Mix,   Model, Delta
        { "Init (Default)",         0.0f,  0.0f,  false,  0.0f, 0.0f,   0.0f, 100.0f, 0, false },
        { "Mastering Hard Clip",    3.0f, -3.0f,  true,  -0.3f, 0.0f,   0.0f, 100.0f, 2, false },
        { "Warm Tube Bus",          4.5f, -4.5f,  true,  -1.0f, 6.0f,   0.0f,  85.0f, 1, false },
        { "Drum Bus Punch",         5.0f, -5.0f,  true,  -2.0f, 2.5f,  45.0f,  90.0f, 2, false },
        { "Tape Glue",              3.5f, -3.5f,  true,  -1.5f, 8.0f, -15.0f, 100.0f, 4, false },
        { "Transformer Weight",     4.0f, -4.0f,  true,  -1.0f, 5.0f,  15.0f,  90.0f, 3, false },
        { "Diode Grit",             6.0f, -6.0f,  true,  -3.0f, 1.5f,  25.0f,  75.0f, 0, false },
        { "Soft Peak Polish",       2.0f, -2.0f,  true,  -0.5f, 9.5f, -25.0f,  80.0f, 4, false }
    };
    return kFactory;
}

void PresetManager::refreshPresets()
{
    const auto previousName = getCurrentPresetName();
    presets.clear();

    // 1. Add built-in factory presets
    for (const auto& f : getFactoryPresets())
        presets.push_back ({ f.name, true, {} });

    // 2. Scan user presets directory
    const auto dir = getUserPresetsDirectory();
    if (dir.isDirectory())
    {
        auto files = dir.findChildFiles (juce::File::findFiles, false, "*" + kExtension);
        files.sort();
        for (const auto& file : files)
            presets.push_back ({ file.getFileNameWithoutExtension(), false, file });
    }

    // Restore selection if possible
    currentPresetIndex = 0;
    for (size_t i = 0; i < presets.size(); ++i)
    {
        if (presets[i].name == previousName)
        {
            currentPresetIndex = static_cast<int> (i);
            break;
        }
    }

    notifyPresetChanged();
}

juce::String PresetManager::getCurrentPresetName() const
{
    if (currentPresetIndex >= 0 && currentPresetIndex < static_cast<int> (presets.size()))
        return presets[static_cast<size_t> (currentPresetIndex)].name;
    return "Init (Default)";
}

bool PresetManager::isCurrentPresetFactory() const noexcept
{
    if (currentPresetIndex >= 0 && currentPresetIndex < static_cast<int> (presets.size()))
        return presets[static_cast<size_t> (currentPresetIndex)].isFactory;
    return true;
}

void PresetManager::applyFactoryPreset (const FactoryPresetData& data)
{
    auto setParam = [this] (const juce::String& id, float value)
    {
        if (auto* param = valueTreeState.getParameter (id))
            param->setValueNotifyingHost (param->convertTo0to1 (value));
    };

    withStateLoadingGuard ([&] {
        setParam ("inputGain",  data.inputGain);
        setParam ("outputGain", data.outputGain);
        setParam ("gainLink",   data.gainLink ? 1.0f : 0.0f);
        setParam ("ceiling",    data.ceiling);
        setParam ("knee",       data.knee);
        setParam ("transient",  data.transient);
        setParam ("mix",        data.mix);
        setParam ("model",      static_cast<float> (data.model));
        setParam ("delta",      data.delta ? 1.0f : 0.0f);
    });
}

bool PresetManager::loadPresetByIndex (int index)
{
    if (index < 0 || index >= static_cast<int> (presets.size()))
        return false;

    const auto& entry = presets[static_cast<size_t> (index)];

    if (entry.isFactory)
    {
        const auto& factory = getFactoryPresets();
        if (index < static_cast<int> (factory.size()))
        {
            applyFactoryPreset (factory[static_cast<size_t> (index)]);
            currentPresetIndex = index;
            notifyPresetChanged();
            return true;
        }
        return false;
    }

    if (! entry.file.existsAsFile())
        return false;

    auto xml = juce::XmlDocument::parse (entry.file);
    if (xml == nullptr || ! xml->hasTagName (valueTreeState.state.getType()))
        return false;

    withStateLoadingGuard ([&] {
        valueTreeState.replaceState (juce::ValueTree::fromXml (*xml));
    });

    currentPresetIndex = index;
    notifyPresetChanged();
    return true;
}

bool PresetManager::loadNextPreset()
{
    if (presets.empty())
        return false;
    const int next = (currentPresetIndex + 1) % static_cast<int> (presets.size());
    return loadPresetByIndex (next);
}

bool PresetManager::loadPreviousPreset()
{
    if (presets.empty())
        return false;
    const int total = static_cast<int> (presets.size());
    const int prev = (currentPresetIndex - 1 + total) % total;
    return loadPresetByIndex (prev);
}

bool PresetManager::saveUserPreset (const juce::String& rawName)
{
    auto cleanName = juce::File::createLegalFileName (rawName.trim());
    if (cleanName.isEmpty())
        return false;

    const auto dir = getUserPresetsDirectory();
    if (! dir.createDirectory())
        return false;

    const auto targetFile = dir.getChildFile (cleanName + kExtension);
    auto state = valueTreeState.copyState();
    auto xml = state.createXml();
    if (xml == nullptr)
        return false;

    if (! xml->writeTo (targetFile))
        return false;

    refreshPresets();

    for (size_t i = 0; i < presets.size(); ++i)
    {
        if (! presets[i].isFactory && presets[i].name.equalsIgnoreCase (cleanName))
        {
            currentPresetIndex = static_cast<int> (i);
            break;
        }
    }

    notifyPresetChanged();
    return true;
}

bool PresetManager::deleteCurrentUserPreset()
{
    if (isCurrentPresetFactory())
        return false;

    const auto file = presets[static_cast<size_t> (currentPresetIndex)].file;
    if (file.existsAsFile() && ! file.deleteFile())
        return false;

    currentPresetIndex = 0;
    refreshPresets();
    return true;
}

void PresetManager::notifyPresetChanged()
{
    if (onPresetListChanged)
        onPresetListChanged();
}

} // namespace Golda
