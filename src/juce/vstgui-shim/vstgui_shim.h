/*
 * A minimal re-implementation, on top of JUCE, of the subset of the VSTGUI 4.3
 * API that EditorWindow.cpp uses. It exists so the original editor code can be
 * compiled unchanged against JUCE instead of VSTGUI + the VST2 SDK.
 *
 * Coordinates follow VSTGUI: a child's CRect is relative to its parent
 * container. Ownership follows VSTGUI reference counting: objects start with a
 * reference count of 1, forget() releases one reference, and a container takes
 * over the reference of every view passed to addView().
 */
#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <cassert>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <functional>
#include <string>
#include <vector>

typedef double CCoord;
typedef const char* UTF8StringPtr;

struct CPoint
{
	CCoord x = 0, y = 0;
	CPoint() = default;
	CPoint(CCoord x_, CCoord y_) : x(x_), y(y_) {}
};

struct CRect
{
	CCoord left = 0, top = 0, right = 0, bottom = 0;

	CRect() = default;
	CRect(CCoord l, CCoord t, CCoord r, CCoord b) : left(l), top(t), right(r), bottom(b) {}
	CRect(const CPoint& origin, const CPoint& size)
		: left(origin.x), top(origin.y), right(origin.x + size.x), bottom(origin.y + size.y) {}

	CCoord getWidth() const { return right - left; }
	CCoord getHeight() const { return bottom - top; }
	CRect& offset(CCoord x, CCoord y) { left += x; right += x; top += y; bottom += y; return *this; }

	juce::Rectangle<int> toJuce() const;
};

struct CColor
{
	uint8_t red = 0, green = 0, blue = 0, alpha = 255;

	CColor() = default;
	CColor(uint8_t r, uint8_t g, uint8_t b, uint8_t a = 255) : red(r), green(g), blue(b), alpha(a) {}

	juce::Colour toJuce() const { return juce::Colour(red, green, blue, alpha); }
};

enum CHoriTxtAlign
{
	kLeftText = 0,
	kCenterText,
	kRightText
};

enum
{
	kLeft = 1 << 1,
	kRight = 1 << 2,
	kTop = 1 << 3,
	kBottom = 1 << 4,
	kHorizontal = 1 << 0,
	kVertical = 1 << 5
};

enum CKnobMode
{
	kCircularMode = 0,
	kRelativCircularMode,
	kLinearMode
};

// VSTGUI 4.3 kNormalFont on macOS.
juce::Font shimNormalFont();

class CBaseObject
{
public:
	virtual ~CBaseObject() = default;
	void remember() { ++refCount; }
	void forget() { if (--refCount <= 0) delete this; }
	int getNbReference() const { return refCount; }

private:
	int refCount = 1;
};

// Looks the PNG up by its original file name in the plugin's BinaryData.
class CBitmap : public CBaseObject
{
public:
	explicit CBitmap(const char* resourceName);

	CCoord getWidth() const { return image.getWidth(); }
	CCoord getHeight() const { return image.getHeight(); }
	const juce::Image& getImage() const { return image; }

	// Draws the bitmap into dest, taking pixels starting at srcOffset (VSTGUI
	// CBitmap::draw semantics: no scaling, clipped to dest).
	void draw(juce::Graphics& g, const juce::Rectangle<int>& dest, CPoint srcOffset = CPoint()) const;

private:
	juce::Image image;
};

class CGradient : public CBaseObject
{
public:
	static CGradient* create(double startOffset, double endOffset, const CColor& c1, const CColor& c2)
	{
		return new CGradient(c1, c2);
	}
	CColor color1, color2;

private:
	CGradient(const CColor& a, const CColor& b) : color1(a), color2(b) {}
};

class UTF8String
{
public:
	UTF8String() = default;
	UTF8String(const std::string& s) : str(s) {}
	const char* get() const { return str.c_str(); }

private:
	std::string str;
};

class CFrame;
class CControl;
class VSTGUIEditorInterface;

class CView : public juce::Component, public CBaseObject
{
public:
	explicit CView(const CRect& size);
	~CView() override = default;

	const CRect& getViewSize() const { return viewSize; }
	void setViewSize(const CRect& size);

	void setDirty(bool state = true) { if (state) repaint(); }
	void invalidRect(const CRect&) { repaint(); }
	void invalid() { repaint(); }

	CFrame* getFrame() const;
	VSTGUIEditorInterface* getEditor() const;

protected:
	CRect viewSize;
};

class CViewContainer : public CView
{
public:
	explicit CViewContainer(const CRect& size);
	~CViewContainer() override;

	bool addView(CView* view);
	void setBackgroundColor(const CColor& c) { backgroundColor = c; repaint(); }
	void setBackground(CBitmap* bitmap);

	void paint(juce::Graphics& g) override;

private:
	std::vector<CView*> children;
	CColor backgroundColor = CColor(0, 0, 0, 0);
	CBitmap* background = nullptr;
};

// Receives the editor's beginEdit/endEdit and wraps listener callbacks, so the
// JUCE side can bracket host gestures and guard engine access.
class VSTGUIEditorInterface
{
public:
	virtual ~VSTGUIEditorInterface() = default;
	virtual void beginEdit(int32_t index) {}
	virtual void endEdit(int32_t index) {}
	virtual int32_t getKnobMode() const { return kLinearMode; }

	// Runs a listener callback. The default runs it directly.
	std::function<void(const std::function<void()>&)> dispatch;
};

class CFrame : public CViewContainer
{
public:
	CFrame(const CRect& size, VSTGUIEditorInterface* editor);

	// ptr is the juce::Component the frame is attached to.
	bool open(void* ptr);
	VSTGUIEditorInterface* getEditor() const { return editor; }

private:
	VSTGUIEditorInterface* editor;
};

class IControlListener
{
public:
	virtual ~IControlListener() = default;
	virtual void valueChanged(CControl* control) = 0;
};

class CControl : public CView
{
public:
	CControl(const CRect& size, IControlListener* listener = nullptr, int32_t tag = 0, CBitmap* background = nullptr);
	~CControl() override;

	int32_t getTag() const { return tag; }
	virtual void setValue(float v) { value = v; repaint(); }
	float getValue() const { return value; }
	void setDefaultValue(float v) { defaultValue = v; }
	float getDefaultValue() const { return defaultValue; }
	virtual void setMin(float v) { vmin = v; }
	virtual void setMax(float v) { vmax = v; }
	float getMin() const { return vmin; }
	float getMax() const { return vmax; }
	void bounceValue() { value = juce::jlimit(vmin, vmax, value); }

	void beginEdit();
	void endEdit();
	// Notifies the listener through the editor's dispatch.
	void valueChanged();

	void looseFocus() {}

protected:
	IControlListener* listener;
	int32_t tag;
	float value = 0.0f;
	float defaultValue = 0.5f;
	float vmin = 0.0f;
	float vmax = 1.0f;
	CBitmap* pBackground;
};

#include "shim_controls_bitmap.h"
#include "shim_controls_text.h"

// --- VST2 AEffGUIEditor replacement ---------------------------------------

struct ERect
{
	int16_t top, left, bottom, right;
};

// Stands in for the AudioEffect* `effect` member of AEffEditor.
class EffectProxy
{
public:
	std::function<void(int32_t, float)> automate;
	void setParameterAutomated(int32_t index, float value) { if (automate) automate(index, value); }
};

class AEffGUIEditor : public VSTGUIEditorInterface
{
public:
	explicit AEffGUIEditor(void* effectPtr) : effect(&effectProxy) { rect = {0, 0, 0, 0}; }
	~AEffGUIEditor() override = default;

	virtual bool open(void* ptr) { systemWindow = ptr; return true; }
	virtual void close() {}
	virtual void idle() {}
	virtual void setParameter(int32_t index, float value) {}

	void setKnobMode(int mode) { knobMode = mode; }
	int32_t getKnobMode() const override { return knobMode; }
	CFrame* getFrame() const { return frame; }

	std::function<void(int32_t)> onBeginEdit;
	std::function<void(int32_t)> onEndEdit;
	void beginEdit(int32_t index) override { if (onBeginEdit) onBeginEdit(index); }
	void endEdit(int32_t index) override { if (onEndEdit) onEndEdit(index); }

	EffectProxy effectProxy;

protected:
	EffectProxy* effect;
	CFrame* frame = nullptr;
	ERect rect;
	void* systemWindow = nullptr;
	int knobMode = kCircularMode;
};
