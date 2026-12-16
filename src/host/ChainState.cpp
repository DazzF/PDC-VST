#include "host/ChainState.h"
#include "host/MissingPlugin.h"

namespace pdc::ChainState
{

bool getDescription (const SlotProcessor& slot, juce::PluginDescription& result)
{
    if (const auto* instance = dynamic_cast<const juce::AudioPluginInstance*> (&slot.getHosted()))
    {
        result = instance->getPluginDescription();
        return true;
    }

    if (const auto* missing = dynamic_cast<const MissingPlugin*> (&slot.getHosted()))
    {
        result = missing->getSavedDescription();
        return true;
    }

    return false;
}

std::unique_ptr<juce::XmlElement> save (const Chain& chain)
{
    auto root = std::make_unique<juce::XmlElement> (rootTag);
    root->setAttribute ("version", currentVersion);

    for (int i = 0; i < chain.getNumSlots(); ++i)
    {
        auto* slot = chain.getSlot (i);
        juce::PluginDescription description;

        if (! getDescription (*slot, description))
        {
            jassertfalse; // a plugin that cannot be described cannot be reloaded
            continue;
        }

        auto* slotXml = root->createNewChildElement (slotTag);
        slotXml->setAttribute ("bypassed", slot->isBypassed());
        slotXml->addChildElement (description.createXml().release());

        juce::MemoryBlock state;
        slot->getStateInformation (state);
        slotXml->createNewChildElement (stateTag)->addTextElement (state.toBase64Encoding());
    }

    return root;
}

RestoreResult restore (Chain& chain, const juce::XmlElement& xml, const PluginFactory& factory)
{
    RestoreResult result;
    chain.clear();

    if (! xml.hasTagName (rootTag) || xml.getIntAttribute ("version") > currentVersion)
        return result;

    for (auto* slotXml : xml.getChildWithTagNameIterator (slotTag))
    {
        juce::PluginDescription description;
        const auto* descriptionXml = slotXml->getChildByName ("PLUGIN");

        if (descriptionXml == nullptr || ! description.loadFromXml (*descriptionXml))
            continue;

        juce::MemoryBlock state;

        if (const auto* stateXml = slotXml->getChildByName (stateTag))
            state.fromBase64Encoding (stateXml->getAllSubText());

        juce::String error;
        auto plugin = factory != nullptr ? factory (description, error) : nullptr;

        if (plugin != nullptr)
        {
            if (state.getSize() > 0)
                plugin->setStateInformation (state.getData(), (int) state.getSize());

            ++result.numRestored;
        }
        else
        {
            result.missing.add (description.name);
            plugin = std::make_unique<MissingPlugin> (description, std::move (state),
                                                      error.isNotEmpty() ? error : "Plugin could not be loaded");
        }

        const auto index = chain.addSlot (std::move (plugin));
        chain.setSlotBypassed (index, slotXml->getBoolAttribute ("bypassed", false));
    }

    return result;
}

} // namespace pdc::ChainState
