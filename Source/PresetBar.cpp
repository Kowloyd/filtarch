// Dio FilterArchitectEditor-a: traka preseta, izbor prikaza i Classic raspored.
#include "PluginEditor.h"

using namespace juce;
namespace id = fa::params::id;
namespace col = fa::ui::colours;

void FilterArchitectEditor::buildPresetBar()
{
    host = &content;
    const auto button = [this] (TextButton& b, const String& tip, std::function<void()> action)
    {
        b.setTooltip (tip);
        b.onClick = std::move (action);
        content.addAndMakeVisible (b);
    };
    button (presetPrevious, "Previous preset", [this] { proc.presets.step (-1); });
    button (presetNext, "Next preset", [this] { proc.presets.step (1); });
    button (presetName, "Browse presets", [this] { showPresetMenu(); });
    button (presetSave, "Save changes to your preset. Factory presets ask for a new name", [this]
    {
        if (proc.presets.currentIsUser()) report (proc.presets.save()); else askPresetName (false);
    });
    button (presetMore, "Save As, rename, import and more", [this] { showPresetActions(); });
    button (viewButton, "Classic shows the essentials. The sound does not change", [this] { proc.classicView = ! proc.classicView; applyView(); });
    presetPrevious.setTitle ("Previous preset");
    presetNext.setTitle ("Next preset");

    // Classic prikaz: osnovna modulacija je prva veza matrice.
    addKnob (classicRate, id::lfo (0, "rate"), "LFO Rate", "Speed of LFO 1");
    addKnob (classicAmount, id::mod (0, "amount"), "LFO Amount", "Amount of the first modulation slot");
    classicNote.setFont (FontOptions (13.0f));
    classicNote.setColour (Label::textColourId, col::quiet);
    classicNote.setJustificationType (Justification::topLeft);
    content.addAndMakeVisible (classicNote);
}

void FilterArchitectEditor::showPresetMenu()
{
    proc.presets.refresh();
    PopupMenu menu;
    menu.setLookAndFeel (&lnf);
    const auto& all = proc.presets.all();
    const auto current = proc.presets.currentName();
    const bool user = proc.presets.currentIsUser();

    String category;
    PopupMenu group;
    bool ticked = false;
    const auto flush = [&] { if (category.isNotEmpty()) menu.addSubMenu (category, group, true, nullptr, ticked); group = {}; ticked = false; };
    for (int i = 0; i < (int) all.size(); ++i)
    {
        const auto& e = all[(size_t) i];
        if (e.category != category) { flush(); category = e.category; if (! e.factory) menu.addSeparator(); }
        const bool here = e.name == current && e.factory != user;
        ticked = ticked || here;
        group.addItem (i + 1, e.name, true, here);
    }
    flush();
    menu.showMenuAsync (PopupMenu::Options().withTargetComponent (presetName), [safe = SafePointer<FilterArchitectEditor> (this)] (int choice)
    {
        if (safe != nullptr && choice > 0 && ! safe->proc.presets.load (choice - 1)) safe->report (Result::fail ("The preset could not be loaded."));
    });
}

void FilterArchitectEditor::showPresetActions()
{
    const bool user = proc.presets.currentIsUser();
    PopupMenu menu;
    menu.setLookAndFeel (&lnf);
    menu.addItem (1, "Save As...");
    menu.addItem (2, "Rename...", user);
    menu.addItem (3, "Delete", user);
    menu.addSeparator();
    menu.addItem (4, "Import...");
    menu.addItem (5, "Export...");
    menu.addItem (6, "Show preset folder");
    menu.addSeparator();
    menu.addItem (7, "Start from Init");
    menu.showMenuAsync (PopupMenu::Options().withTargetComponent (presetMore), [safe = SafePointer<FilterArchitectEditor> (this)] (int choice)
    {
        if (safe == nullptr) return;
        auto& presets = safe->proc.presets;
        if (choice == 1) safe->askPresetName (false);
        if (choice == 2) safe->askPresetName (true);
        if (choice == 3)
            AlertWindow::showOkCancelBox (MessageBoxIconType::QuestionIcon, "Delete preset", "Move \"" + presets.currentName() + "\" to the bin?", "Delete", "Cancel", safe.getComponent(),
                                          ModalCallbackFunction::create ([safe] (int ok) { if (safe != nullptr && ok == 1) safe->report (safe->proc.presets.remove()); }));
        if (choice == 4 || choice == 5) safe->choosePresetFile (choice == 5);
        if (choice == 6) { presets.getFolder().createDirectory(); presets.getFolder().revealToUser(); }
        if (choice == 7) presets.loadInitial();
    });
}

void FilterArchitectEditor::askPresetName (bool renaming)
{
    auto* w = new AlertWindow (renaming ? "Rename preset" : "Save preset", "Preset name", MessageBoxIconType::NoIcon, this);
    w->addTextEditor ("name", proc.presets.currentName());
    w->addButton (renaming ? "Rename" : "Save", 1, KeyPress (KeyPress::returnKey));
    w->addButton ("Cancel", 0, KeyPress (KeyPress::escapeKey));
    w->enterModalState (true, ModalCallbackFunction::create ([safe = SafePointer<FilterArchitectEditor> (this), w, renaming] (int result)
    {
        if (result != 1 || safe == nullptr) return;
        const auto wanted = w->getTextEditorContents ("name");
        auto& presets = safe->proc.presets;
        if (renaming) { safe->report (presets.rename (wanted)); return; }
        if (! presets.userPresetExists (wanted)) { safe->report (presets.saveAs (wanted, false)); return; }
        AlertWindow::showOkCancelBox (MessageBoxIconType::QuestionIcon, "Replace preset", "\"" + wanted + "\" already exists. Replace it?", "Replace", "Cancel", safe.getComponent(),
                                      ModalCallbackFunction::create ([safe, wanted] (int ok) { if (safe != nullptr && ok == 1) safe->report (safe->proc.presets.saveAs (wanted, true)); }));
    }), true);
}

void FilterArchitectEditor::choosePresetFile (bool exporting)
{
    const auto folder = File::getSpecialLocation (File::userDocumentsDirectory);
    chooser = std::make_unique<FileChooser> (exporting ? "Export preset" : "Import preset",
                                             exporting ? folder.getChildFile (File::createLegalFileName (proc.presets.currentName()) + ".fapreset") : folder, "*.fapreset");
    const int mode = exporting ? FileBrowserComponent::saveMode | FileBrowserComponent::canSelectFiles | FileBrowserComponent::warnAboutOverwriting
                               : FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles;
    chooser->launchAsync (mode, [this, exporting] (const FileChooser& c)
    {
        const auto file = c.getResult();
        if (file == File()) return;
        report (exporting ? proc.presets.exportTo (file) : proc.presets.import (file));
    });
}

void FilterArchitectEditor::report (const Result& r)
{
    if (r.failed()) AlertWindow::showMessageBoxAsync (MessageBoxIconType::WarningIcon, "Presets", r.getErrorMessage(), "OK", this);
}

void FilterArchitectEditor::updatePresetBar (const fa::dsp::EngineParams& p)
{
    if (++presetTick % 6 == 0 || presetTick < 3)       // provjera izmjena pet puta u sekundi je dovoljna
        presetName.setButtonText (proc.presets.currentName() + (proc.presets.isModified() ? " *" : ""));

    if (proc.classicView != shownClassic) applyView();
    if (! shownClassic) return;

    // Classic prikaz krije kontrole, ali ne smije kriti da nesto radi.
    StringArray active;
    if (p.blend > 0.0)                                                        active.add ("Model B");
    if (p.seq.run)                                                            active.add ("Sequencer");
    if (std::abs (p.feedback.amount) > 0.0)                                   active.add ("Feedback");
    if (p.saturation.type != fa::dsp::SaturationType::Off)                    active.add ("Saturation");
    if (p.spectral.on)                                                        active.add ("Spectral");
    if (p.generative.drift > 0.0 || p.generative.evolve > 0.0)                active.add ("Drift");
    for (size_t i = 1; i < p.mod.slots.size(); ++i)
        if (p.mod.slots[i].source != fa::dsp::ModSource::None && p.mod.slots[i].dest != fa::dsp::ModDest::None && std::abs (p.mod.slots[i].amount) > 0.0) { active.add ("Modulation"); break; }
    classicNote.setText (active.isEmpty() ? String() : "Also active: " + active.joinIntoString (", "), dontSendNotification);

    const auto& first = p.mod.slots[0];
    const bool routed = first.source == fa::dsp::ModSource::Lfo1 && first.dest != fa::dsp::ModDest::None;
    classicAmount.label.setText (routed ? "To " + fa::params::destNames()[(int) first.dest] : String ("Unused"), dontSendNotification);
    classicAmount.slider.setEnabled (routed); classicAmount.slider.setAlpha (routed ? 1.0f : 0.4f);
    classicRate.slider.setEnabled (! p.mod.lfo[0].sync); classicRate.slider.setAlpha (p.mod.lfo[0].sync ? 0.4f : 1.0f);
}

void FilterArchitectEditor::applyView()
{
    shownClassic = proc.classicView;
    const bool full = ! shownClassic;
    viewButton.setButtonText (full ? "Classic view" : "Full view");

    for (auto* c : { &modelB, &routing, &quality }) { c->box.setVisible (full); c->label.setVisible (full); }
    for (auto* k : { &blend, &offsetB, &responseB, &input, &keyTrack }) { k->slider.setVisible (full); k->label.setVisible (full); }
    for (auto* k : { &classicRate, &classicAmount }) { k->slider.setVisible (shownClassic); k->label.setVisible (shownClassic); }
    classicNote.setVisible (shownClassic);
    for (auto* tab : { &modulationTab, &sequencerTab, &driveTab, &spectralTab, &motionTab }) tab->setVisible (full);
    showPage (page);

    const int height = full ? kH : kClassicH;
    const double scale = getWidth() > 0 ? (double) getWidth() / kW : 1.0;
    getConstrainer()->setFixedAspectRatio ((double) kW / height);
    setResizeLimits (862, roundToInt (862.0 * height / kW), 2300, roundToInt (2300.0 * height / kW));
    setSize (roundToInt (kW * scale), roundToInt (height * scale));
    resized();
    repaint();
}
