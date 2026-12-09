
#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include <array>
#include <functional>
#include "Constants.h"

#ifndef ANALOGY_PRESETMANAGER_H
#define ANALOGY_PRESETMANAGER_H

#endif //ANALOGY_PRESETMANAGER_H


class PresetManager
{
public:
    PresetManager (juce::AudioProcessorValueTreeState& a,
                   const juce::Array<juce::File>& modelFiles,
                   std::function<void()> onPresetLoaded)
        : apvts (a), models (modelFiles), loaded (std::move (onPresetLoaded))
    {
    }

    // 保存場所（macOS: ~/Library/Application Support/Analogy/Presets）
    juce::File getFolder() const
    {
        auto dir = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory);
       #if JUCE_MAC
        dir = dir.getChildFile ("Application Support");   // JUCE は ~/Library を返すので補う
       #endif
        return dir.getChildFile ("Analogy").getChildFile ("Presets");
    }

    static juce::String sanitise (const juce::String& rawName)
    {
        return juce::File::createLegalFileName (rawName.trim());
    }

    juce::StringArray getPresetNames() const
    {
        juce::StringArray names;
        for (const auto& f : getFolder().findChildFiles (juce::File::findFiles, false, "*.preset"))
            names.add (f.getFileNameWithoutExtension());
        names.sortNatural();
        return names;
    }

    bool exists (const juce::String& name) const
    {
        return name.isNotEmpty() && fileFor (name).existsAsFile();
    }

    // 最後に読み込む／保存したプリセット名（APVTS の状態に入っているので、
    // エディターを閉じても、DAWのセッションを保存しても残る）
    juce::String getCurrentName() const
    {
        return apvts.state.getProperty (nameKey).toString();
    }

    bool save (const juce::String& rawName)
    {
        const auto name = sanitise (rawName);
        if (name.isEmpty())
            return false;

        if (! getFolder().createDirectory().wasOk())
            return false;

        apvts.state.setProperty (nameKey, name, nullptr);

        // 状態のコピーに、モデルのファイル名も書き足す（番号だけだと、モデルを増減したときにずれる）
        auto state = apvts.copyState();
        for (int k = 0; k < numOscs; ++k)
        {
            const auto id = modelParamID (k);
            const auto modelName = currentModelName (id);
            if (modelName.isNotEmpty())
                state.setProperty (id + "Name", modelName, nullptr);
        }

        if (auto xml = state.createXml())
            return xml->writeTo (fileFor (name));

        return false;
    }

    bool load (const juce::String& name)
    {
        auto xml = juce::XmlDocument::parse (fileFor (name));
        if (xml == nullptr || ! xml->hasTagName (apvts.state.getType()))
            return false;

        auto tree = juce::ValueTree::fromXml (*xml);

        // モデルはファイル名から番号を探し直す
        std::array<int, numOscs> modelIndex;
        modelIndex.fill (-1);

        for (int k = 0; k < numOscs; ++k)
        {
            const auto key = modelParamID (k) + "Name";
            if (tree.hasProperty (key))
            {
                const int idx = findModelIndex (tree[key].toString());
                if (idx < 0)
                    DBG ("Preset model not found: " << tree[key].toString());

                modelIndex[(size_t) k] = juce::jmax (0, idx);   // 見つからなければ0番
                tree.removeProperty (key, nullptr);              // 状態には残さない
            }
        }

        tree.setProperty (nameKey, sanitise (name), nullptr);

        // プリセットに無いパラメーターが前の値のまま残らないよう、先に全部デフォルトへ戻す
        for (auto* p : apvts.processor.getParameters())
            p->setValueNotifyingHost (p->getDefaultValue());

        apvts.replaceState (tree);

        for (int k = 0; k < numOscs; ++k)
        {
            if (modelIndex[(size_t) k] >= 0)
                if (auto* p = apvts.getParameter (modelParamID (k)))
                    p->setValueNotifyingHost (p->convertTo0to1 ((float) modelIndex[(size_t) k]));
        }

        if (loaded)
            loaded();   // モデルの再読み込みを依頼する

        return true;
    }

    bool remove (const juce::String& name)
    {
        auto f = fileFor (name);
        const bool ok = f.moveToTrash() || f.deleteFile();

        if (ok && getCurrentName() == name)
            apvts.state.setProperty (nameKey, "", nullptr);

        return ok;
    }

private:
    juce::File fileFor (const juce::String& name) const
    {
        return getFolder().getChildFile (sanitise (name) + ".preset");
    }

    static juce::String modelParamID (int k)
    {
        return "osc" + juce::String (k + 1) + "_model";
    }

    juce::String currentModelName (const juce::String& id) const
    {
        if (auto* raw = apvts.getRawParameterValue (id))
        {
            const int idx = juce::roundToInt (raw->load());
            if (juce::isPositiveAndBelow (idx, models.size()))
                return models[idx].getFileNameWithoutExtension();
        }
        return {};
    }

    int findModelIndex (const juce::String& name) const
    {
        for (int i = 0; i < models.size(); ++i)
            if (models[i].getFileNameWithoutExtension() == name)
                return i;
        return -1;
    }

    juce::AudioProcessorValueTreeState& apvts;
    const juce::Array<juce::File>&      models;
    std::function<void()>               loaded;

    inline static const juce::Identifier nameKey { "presetName" };
};