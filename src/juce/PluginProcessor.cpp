#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "BinaryData.h"

namespace
{
juce::File presetsRoot()
{
	return juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
		.getChildFile("Application Support/Digits/Presets");
}

juce::String paramID(int index)
{
	return "p" + juce::String(index);
}
}

void DigitsProcessor::installFactoryPresets()
{
	auto root = presetsRoot();
	if (!root.isDirectory())
	{
		juce::MemoryInputStream zipStream(BinaryData::Presets_zip, BinaryData::Presets_zipSize, false);
		juce::ZipFile zip(zipStream);
		zip.uncompressTo(root.getParentDirectory(), false);
	}
	// PatchBankList saves user patches here and expects it to exist.
	root.getChildFile("User").createDirectory();
}

DigitsProcessor::DigitsProcessor()
	: AudioProcessor(BusesProperties().withOutput("Output", juce::AudioChannelSet::stereo(), true))
{
	installFactoryPresets();
	core = std::make_unique<VstCore>(nullptr);

	core->onUpdateDisplay = [this]
	{
		updateHostDisplay(ChangeDetails().withProgramChanged(true));
	};
	core->onEditorParameter = [this](int index, float value)
	{
		if (!juce::MessageManager::existsAndIsCurrentThread())
			return;
		if (auto* ed = dynamic_cast<DigitsEditor*>(getActiveEditor()))
			ed->coreParameterChanged(index, value);
	};

	for (int i = 0; i < VstCore::kNumParams; ++i)
	{
		const float initial = core->getParameter(i);
		applied[(size_t)i] = initial;

		auto attributes = juce::AudioParameterFloatAttributes().withStringFromValueFunction(
			[i](float value, int)
			{
				char text[kVstMaxParamStrLen + 1] = {};
				VstCore::FormatParameterDisplay(i, value, text);
				return juce::String(text);
			});

		auto* p = new juce::AudioParameterFloat(juce::ParameterID(paramID(i), 1), VstCore::s_paramNames[i],
												juce::NormalisableRange<float>(0.0f, 1.0f), initial, attributes);
		params.push_back(p);
		addParameter(p);
	}
}

DigitsProcessor::~DigitsProcessor() = default;

bool DigitsProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
	return layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo()
		&& layouts.getMainInputChannelSet().isDisabled();
}

void DigitsProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
	const juce::ScopedLock sl(engineLock);
	preparedBlockSize = juce::jmax(1, samplesPerBlock);
	core->setBlockSize(preparedBlockSize);
	core->setSampleRate((float)sampleRate);
}

void DigitsProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
	juce::ScopedNoDenormals noDenormals;
	const juce::ScopedLock sl(engineLock);

	applyPendingParameters();

	const int total = buffer.getNumSamples();
	float* outL = buffer.getWritePointer(0);
	float* outR = buffer.getWritePointer(1);

	auto event = midi.cbegin();
	for (int pos = 0; pos < total; pos += preparedBlockSize)
	{
		const int n = juce::jmin(preparedBlockSize, total - pos);

		for (; event != midi.cend() && (*event).samplePosition < pos + n; ++event)
		{
			const auto meta = *event;
			if (meta.numBytes > 3)
				continue;

			VstMidiEvent vstEvent;
			vstEvent.midiData[0] = vstEvent.midiData[1] = vstEvent.midiData[2] = 0;
			for (int b = 0; b < meta.numBytes; ++b)
				vstEvent.midiData[b] = (char)meta.data[b];
			vstEvent.deltaFrames = meta.samplePosition - pos;

			VstEvents events;
			events.numEvents = 1;
			events.events[0] = &vstEvent;
			events.events[1] = nullptr;
			core->processEvents(&events);
		}

		float* outs[2] = { outL + pos, outR + pos };
		core->processReplacing(nullptr, outs, n);
	}
}

void DigitsProcessor::applyPendingParameters()
{
	for (int i = 0; i < VstCore::kNumParams; ++i)
	{
		const float v = params[(size_t)i]->get();
		if (v != applied[(size_t)i].load())
		{
			applied[(size_t)i] = v;
			core->setParameter(i, v);
		}
	}
}

void DigitsProcessor::syncParametersFromCore()
{
	for (int i = 0; i < VstCore::kNumParams; ++i)
	{
		const float v = core->getParameter(i);
		if (v != params[(size_t)i]->get())
		{
			applied[(size_t)i] = v;
			if (gestureActive[(size_t)i])
				params[(size_t)i]->setValueNotifyingHost(v);
			else
			{
				params[(size_t)i]->beginChangeGesture();
				params[(size_t)i]->setValueNotifyingHost(v);
				params[(size_t)i]->endChangeGesture();
			}
		}
	}
}

void DigitsProcessor::setParameterFromEditor(int index, float value)
{
	core->setParameter(index, value);
	applied[(size_t)index] = value;
	auto* p = params[(size_t)index];
	if (gestureActive[(size_t)index])
		p->setValueNotifyingHost(value);
	else
	{
		p->beginChangeGesture();
		p->setValueNotifyingHost(value);
		p->endChangeGesture();
	}
}

void DigitsProcessor::beginGesture(int index)
{
	if (!gestureActive[(size_t)index])
	{
		gestureActive[(size_t)index] = true;
		params[(size_t)index]->beginChangeGesture();
	}
}

void DigitsProcessor::endGesture(int index)
{
	if (gestureActive[(size_t)index])
	{
		gestureActive[(size_t)index] = false;
		params[(size_t)index]->endChangeGesture();
	}
}

const juce::String DigitsProcessor::getProgramName(int)
{
	char name[kVstMaxProgNameLen + 1] = {};
	core->getProgramName(name);
	return juce::String(name);
}

void DigitsProcessor::getStateInformation(juce::MemoryBlock& destData)
{
	const juce::ScopedLock sl(engineLock);
	applyPendingParameters();
	char* chunk = nullptr;
	const VstInt32 len = core->getChunk((void**)&chunk, true);
	destData.replaceAll(chunk, (size_t)len);
}

void DigitsProcessor::setStateInformation(const void* data, int sizeInBytes)
{
	if (data == nullptr || sizeInBytes <= 2)
		return;
	juce::HeapBlock<char> copy((size_t)sizeInBytes);
	memcpy(copy.get(), data, (size_t)sizeInBytes);

	const juce::ScopedLock sl(engineLock);
	core->setChunk(copy.get(), sizeInBytes, true);
	syncParametersFromCore();
}

juce::AudioProcessorEditor* DigitsProcessor::createEditor()
{
	return new DigitsEditor(*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
	return new DigitsProcessor();
}
