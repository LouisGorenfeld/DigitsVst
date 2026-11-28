#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <array>
#include <memory>
#include "PluginProcessor.h"

class EditorWindow;

// Hosts the original EditorWindow (built on the VSTGUI shim) inside a JUCE editor.
class DigitsEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
	explicit DigitsEditor(DigitsProcessor&);
	~DigitsEditor() override;

	// The core reported a parameter change on the message thread.
	void coreParameterChanged(int index, float value);

	void paint(juce::Graphics&) override {}

private:
	void timerCallback() override;

	DigitsProcessor& processor;
	std::unique_ptr<EditorWindow> window;
	std::array<float, VstCore::kNumParams> shownValues {};
};
