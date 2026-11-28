/*
 * Offline helper for checking the port without a DAW:
 *   DigitsTool snapshot <out.png> [scale]       renders the editor to a PNG
 *   DigitsTool render <out.raw> [bank] [patch]   renders a fixed MIDI phrase to
 *                                                  interleaved stereo float32 at 48 kHz
 */
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include "PluginProcessor.h"
#include "EditorWindow.h"

static int snapshot(const juce::File& out, float scale)
{
	DigitsProcessor proc;
	std::unique_ptr<juce::AudioProcessorEditor> ed(proc.createEditor());
	auto image = ed->createComponentSnapshot(ed->getLocalBounds(), true, scale);
	out.deleteFile();
	juce::FileOutputStream stream(out);
	juce::PNGImageFormat png;
	return png.writeImageToStream(image, stream) ? 0 : 1;
}

static int render(const juce::File& out, const juce::String& bank, const juce::String& patch)
{
	DigitsProcessor proc;
	auto& core = proc.getCore();
	if (bank.isNotEmpty())
	{
		auto& pb = core.GetPatchBankList();
		pb.GetBankList();
		pb.SetCurBankDir(bank.toStdString());
		pb.GetPatchList();
		pb.SetCurPatch(patch.toStdString());
		const juce::ScopedLock sl(proc.getEngineLock());
		if (!core.LoadFXP(pb.GetCurBankDir() + patch.toStdString() + ".fxp"))
			return 2;
		proc.syncParametersFromCore();
	}

	const double sr = 48000.0;
	const int block = 256;
	proc.setPlayConfigDetails(0, 2, sr, block);
	proc.prepareToPlay(sr, block);

	const int totalBlocks = (int)(sr * 4 / block);
	juce::AudioBuffer<float> buf(2, block);
	juce::FileOutputStream stream(out.withFileExtension("raw"));
	stream.setPosition(0);
	stream.truncate();
	const int notes[] = { 48, 55, 60, 64, 67 };
	for (int b = 0; b < totalBlocks; ++b)
	{
		juce::MidiBuffer midi;
		const int sampleStart = b * block;
		for (int n = 0; n < 5; ++n)
		{
			const int on = (int)(sr * 0.25 * n) + 37;
			const int off = on + (int)(sr * 1.5);
			if (on >= sampleStart && on < sampleStart + block)
				midi.addEvent(juce::MidiMessage::noteOn(1, notes[n], (juce::uint8)100), on - sampleStart);
			if (off >= sampleStart && off < sampleStart + block)
				midi.addEvent(juce::MidiMessage::noteOff(1, notes[n]), off - sampleStart);
		}
		buf.clear();
		proc.processBlock(buf, midi);
		for (int i = 0; i < block; ++i)
		{
			float l = buf.getSample(0, i), r = buf.getSample(1, i);
			stream.write(&l, 4);
			stream.write(&r, 4);
		}
	}
	return 0;
}

int main(int argc, char* argv[])
{
	juce::ScopedJuceInitialiser_GUI init;
	if (argc >= 3 && juce::String(argv[1]) == "snapshot")
		return snapshot(juce::File::getCurrentWorkingDirectory().getChildFile(argv[2]), argc >= 4 ? juce::String(argv[3]).getFloatValue() : 1.0f);
	if (argc >= 3 && juce::String(argv[1]) == "render")
		return render(juce::File::getCurrentWorkingDirectory().getChildFile(argv[2]), argc >= 4 ? argv[3] : "", argc >= 5 ? argv[4] : "");
	fprintf(stderr, "usage: DigitsTool snapshot <out.png> [scale] | render <out.raw> [bank patch]\n");
	return 1;
}
