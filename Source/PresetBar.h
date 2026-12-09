#pragma once
#include "UiParts.h"
#include "PresetManager.h"

#ifndef ANALOGY_PRESETBAR_H
#define ANALOGY_PRESETBAR_H

#endif //ANALOGY_PRESETBAR_H


// ヘッダーに置くプリセットバー：[ プリセット名 ▼ ][Save][Delete]
class PresetBar : public juce::Component
{
public:
    explicit PresetBar (PresetManager& pm) : manager (pm)
    {
        presetBox.setTextWhenNothingSelected ("Preset");
        presetBox.onChange = [this] { loadSelected(); };
        addAndMakeVisible (presetBox);

        saveBtn.onClick   = [this] { askSave(); };
        deleteBtn.onClick = [this] { askDelete(); };
        addAndMakeVisible (saveBtn);
        addAndMakeVisible (deleteBtn);

        refreshList();
    }

    void resized() override
    {
        auto r = getLocalBounds();
        deleteBtn.setBounds (r.removeFromRight (58));
        r.removeFromRight (4);
        saveBtn.setBounds (r.removeFromRight (52));
        r.removeFromRight (4);
        presetBox.setBounds (r);
    }

private:
    // 一覧を作り直し、今のプリセット名があればそれを選んだ状態にする
    void refreshList()
    {
        presetBox.clear (juce::dontSendNotification);

        const auto names = manager.getPresetNames();
        for (int i = 0; i < names.size(); ++i)
            presetBox.addItem (names[i], i + 1);

        const int idx = names.indexOf (manager.getCurrentName());
        presetBox.setSelectedId (idx >= 0 ? idx + 1 : 0, juce::dontSendNotification);
    }

    void loadSelected()
    {
        if (presetBox.getSelectedId() <= 0)
            return;

        if (! manager.load (presetBox.getText()))
            showMessage ("Failed to load the preset.");
    }

    //------------------------------------------------------------------ 保存
    void askSave()
    {
        auto* w = new juce::AlertWindow ("Save Preset", "Enter a preset name:",
                                         juce::MessageBoxIconType::NoIcon);
        w->addTextEditor ("name", manager.getCurrentName());
        w->addButton ("Save",   1, juce::KeyPress (juce::KeyPress::returnKey));
        w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));

        juce::Component::SafePointer<PresetBar> safeThis (this);

        w->enterModalState (true,
            juce::ModalCallbackFunction::create ([safeThis, w] (int result)
            {
                if (result == 1 && safeThis != nullptr)
                    safeThis->trySave (w->getTextEditorContents ("name"));
            }),
            true);   // 閉じたら自動で破棄
    }

    void trySave (const juce::String& rawName)
    {
        const auto name = PresetManager::sanitise (rawName);
        if (name.isEmpty())
            return;

        if (! manager.exists (name))
        {
            doSave (name);
            return;
        }

        // 同じ名前があれば、上書きしてよいか確認する
        juce::Component::SafePointer<PresetBar> safeThis (this);

        juce::AlertWindow::showOkCancelBox (
            juce::MessageBoxIconType::QuestionIcon,
            "Overwrite?", "\"" + name + "\" already exists. Overwrite it?",
            "Overwrite", "Cancel", this,
            juce::ModalCallbackFunction::create ([safeThis, name] (int result)
            {
                if (result == 1 && safeThis != nullptr)
                    safeThis->doSave (name);
            }));
    }

    void doSave (const juce::String& name)
    {
        if (manager.save (name))
            refreshList();
        else
            showMessage ("Failed to save the preset.");
    }

    //------------------------------------------------------------------ 削除
    void askDelete()
    {
        const auto name = manager.getCurrentName();
        if (! manager.exists (name))
            return;   // プリセットが選ばれていない

        juce::Component::SafePointer<PresetBar> safeThis (this);

        juce::AlertWindow::showOkCancelBox (
            juce::MessageBoxIconType::WarningIcon,
            "Delete Preset", "Delete \"" + name + "\"?",
            "Delete", "Cancel", this,
            juce::ModalCallbackFunction::create ([safeThis, name] (int result)
            {
                if (result == 1 && safeThis != nullptr)
                {
                    safeThis->manager.remove (name);
                    safeThis->refreshList();
                }
            }));
    }

    void showMessage (const juce::String& text)
    {
        juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Preset", text);
    }

    PresetManager& manager;

    juce::ComboBox   presetBox;
    juce::TextButton saveBtn   { "Save" };
    juce::TextButton deleteBtn { "Delete" };
};