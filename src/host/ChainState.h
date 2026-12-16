#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include "host/Chain.h"

#include <functional>
#include <memory>

namespace pdc
{

/** Saves and restores a chain: which plugins, in what order, and each plugin's own state.

    Format (XML, stored as JUCE binary XML in the host's state):

        <PDCHost version="1">
          <Slot bypassed="0|1">
            <PLUGIN .../>                    PluginDescription::createXml()
            <State>base64</State>            the hosted plugin's getStateInformation()
          </Slot>
          ...
        </PDCHost>

    Offsets and latencies are not saved; they are recomputed when the chain is rebuilt.
*/
namespace ChainState
{
    inline constexpr int currentVersion = 1;
    inline const juce::Identifier rootTag  { "PDCHost" };
    inline const juce::Identifier slotTag  { "Slot" };
    inline const juce::Identifier stateTag { "State" };

    /** Creates a plugin instance from a saved description. Returns nullptr and sets error on failure. */
    using PluginFactory = std::function<std::unique_ptr<juce::AudioProcessor> (const juce::PluginDescription&,
                                                                               juce::String& error)>;

    /** The description of a slot's plugin: from the plugin itself, or the one saved in a placeholder.
        Returns false for plugins that cannot describe themselves. */
    bool getDescription (const SlotProcessor& slot, juce::PluginDescription& result);

    std::unique_ptr<juce::XmlElement> save (const Chain& chain);

    struct RestoreResult
    {
        int numRestored = 0;
        juce::StringArray missing; // names of plugins replaced by a MissingPlugin placeholder
    };

    /** Replaces the chain's slots with those in xml. Message thread. Unknown versions or tags leave
        the chain empty and return an empty result. */
    RestoreResult restore (Chain& chain, const juce::XmlElement& xml, const PluginFactory& factory);
}

} // namespace pdc
