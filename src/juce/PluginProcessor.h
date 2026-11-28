/*
 * JUCE wrapper around the original VstCore engine.
 *
 * VstCore stays the single source of truth for patch state. JUCE parameters
 * mirror its 0..1 values one to one: host changes are pushed into the core
 * under engineLock (from processBlock, or from the editor timer when audio is
 * not running), and changes that originate in the core (patch loads, state
 * restore) are pushed back to the host with syncParametersFromCore().
 */
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <array>
#include <atomic>
#include <memory>
#include "VstCore.h"

class DigitsProcessor : public juce::AudioProcessor
{
public:
	DigitsProcessor();
	~DigitsProcessor() override;

	void prepareToPlay(double sampleRate, int samplesPerBlock) override;
	void releaseResources() override {}
	bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
	void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
	using AudioProcessor::processBlock;

	juce::AudioProcessorEditor* createEditor() override;
	bool hasEditor() const override { return true; }

	const juce::String getName() const override { return "Digits"; }
	bool acceptsMidi() const override { return true; }
	bool producesMidi() const override { return false; }
	bool isMidiEffect() const override { return false; }
	double getTailLengthSeconds() const override { return 0.0; }

	int getNumPrograms() override { return 1; }
	int getCurrentProgram() override { return 0; }
	void setCurrentProgram(int) override {}
	const juce::String getProgramName(int) override;
	void changeProgramName(int, const juce::String&) override {}

	void getStateInformation(juce::MemoryBlock& destData) override;
	void setStateInformation(const void* data, int sizeInBytes) override;

	VstCore& getCore() { return *core; }
	juce::CriticalSection& getEngineLock() { return engineLock; }

	// Called on the message thread from the editor. Applies a value to the
	// core immediately and reports it to the host. Must hold engineLock.
	void setParameterFromEditor(int index, float value);
	void beginGesture(int index);
	void endGesture(int index);

	// Pushes host-side parameter changes into the core. Must hold engineLock.
	void applyPendingParameters();
	// Reports core-side changes (e.g. a patch load) to the host. Must hold engineLock.
	void syncParametersFromCore();

private:
	static void installFactoryPresets();

	std::unique_ptr<VstCore> core;
	std::vector<juce::AudioParameterFloat*> params;
	std::array<std::atomic<float>, VstCore::kNumParams> applied;
	std::array<bool, VstCore::kNumParams> gestureActive {};
	juce::CriticalSection engineLock;
	int preparedBlockSize = 1024;

	JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(DigitsProcessor)
};
