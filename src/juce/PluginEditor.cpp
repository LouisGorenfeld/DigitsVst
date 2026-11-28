#include "PluginEditor.h"
#include "EditorWindow.h"

namespace
{
// EditorWindow keeps its status text for 100 idle() calls; VST2 hosts
// typically call effEditIdle at about this rate.
constexpr int kIdleHz = 30;
}

DigitsEditor::DigitsEditor(DigitsProcessor& p) : AudioProcessorEditor(p), processor(p)
{
	setSize(890, 440);
	setOpaque(true);

	window = std::make_unique<EditorWindow>(&processor.getCore());

	window->effectProxy.automate = [this](int32_t index, float value)
	{
		if (index >= 0 && index < VstCore::kNumParams)
			processor.setParameterFromEditor(index, value);
		else
			window->setParameter(index, value);
	};
	window->onBeginEdit = [this](int32_t index)
	{
		if (index >= 0 && index < VstCore::kNumParams)
			processor.beginGesture(index);
	};
	window->onEndEdit = [this](int32_t index)
	{
		if (index >= 0 && index < VstCore::kNumParams)
			processor.endGesture(index);
	};
	window->dispatch = [this](const std::function<void()>& callback)
	{
		const juce::ScopedLock sl(processor.getEngineLock());
		callback();
		processor.syncParametersFromCore();
	};

	{
		const juce::ScopedLock sl(processor.getEngineLock());
		window->open(this);
		for (int i = 0; i < VstCore::kNumParams; ++i)
			shownValues[(size_t)i] = processor.getCore().getParameter(i);
	}

	startTimerHz(kIdleHz);
}

DigitsEditor::~DigitsEditor()
{
	stopTimer();
	window->close();
	window.reset();
}

void DigitsEditor::coreParameterChanged(int index, float value)
{
	if (!window || index < 0 || index >= VstCore::kNumParams)
		return;
	shownValues[(size_t)index] = value;
	window->setParameter(index, value);
}

void DigitsEditor::timerCallback()
{
	{
		const juce::ScopedLock sl(processor.getEngineLock());
		processor.applyPendingParameters();
	}

	auto& core = processor.getCore();
	for (int i = 0; i < VstCore::kNumParams; ++i)
	{
		if (i == VstCore::kDelLoss)
			continue;
		const float v = core.getParameter(i);
		if (v != shownValues[(size_t)i])
			coreParameterChanged(i, v);
	}

	window->idle();
}
