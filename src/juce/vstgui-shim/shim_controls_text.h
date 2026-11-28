// Text-based controls: CParamDisplay, CTextLabel, CTextEdit, COptionMenu,
// CTextButton, CCheckBox. Included from vstgui_shim.h; do not include directly.
#pragma once

class CParamDisplay : public CControl
{
public:
	CParamDisplay(const CRect& size, CBitmap* background = nullptr, const int32_t style = 0);

	void setFontColor(const CColor& c) { fontColor = c; repaint(); }
	void setBackColor(const CColor& c) { backColor = c; repaint(); }
	void setFrameColor(const CColor& c) { frameColor = c; repaint(); }
	void setHoriAlign(CHoriTxtAlign a) { horiTxtAlign = a; repaint(); }
	void setStyle(int32_t s) { style = s; repaint(); }

	void paint(juce::Graphics& g) override;

protected:
	// Draws background, frame and text (CParamDisplay::draw / drawBack / drawText).
	void drawBack(juce::Graphics& g);
	void drawPlatformText(juce::Graphics& g, const juce::String& text);

	CColor fontColor = CColor(255, 255, 255);
	CColor backColor = CColor(0, 0, 0);
	CColor frameColor = CColor(0, 0, 0);
	CHoriTxtAlign horiTxtAlign = kCenterText;
	int32_t style;
	CCoord frameWidth = 1;
};

class CTextLabel : public CParamDisplay
{
public:
	CTextLabel(const CRect& size, UTF8StringPtr txt = nullptr, CBitmap* background = nullptr,
			   const int32_t style = 0);

	virtual void setText(UTF8StringPtr txt);
	UTF8String getText() const { return UTF8String(text.toStdString()); }

	void paint(juce::Graphics& g) override;

protected:
	juce::String text;
};

class CTextEdit : public CTextLabel
{
public:
	CTextEdit(const CRect& size, IControlListener* listener, int32_t tag, UTF8StringPtr txt = nullptr,
			  CBitmap* background = nullptr, const int32_t style = 0);
	~CTextEdit() override;

	void setText(UTF8StringPtr txt) override;
	void looseFocus();

	void paint(juce::Graphics& g) override;
	void mouseDown(const juce::MouseEvent& e) override;
	void resized() override;

private:
	struct OutsideClickListener;
	void startEditing();
	void endEditing(bool commitText);

	std::unique_ptr<juce::TextEditor> editor;
	std::unique_ptr<OutsideClickListener> outsideClicks;
};

class COptionMenu : public CParamDisplay
{
public:
	COptionMenu(const CRect& size, IControlListener* listener, int32_t tag, CBitmap* background = nullptr,
				CBitmap* bgWhenClick = nullptr, const int32_t style = 0);

	void addEntry(UTF8StringPtr title, int32_t index = -1);
	void removeAllEntry();
	int32_t getNbEntries() const { return (int32_t)entries.size(); }
	int32_t getCurrentIndex() const { return currentIndex; }
	void setValue(float v) override;

	void paint(juce::Graphics& g) override;
	void mouseDown(const juce::MouseEvent& e) override;

private:
	std::vector<juce::String> entries;
	int32_t currentIndex = -1;
};

class CTextButton : public CControl
{
public:
	enum Style
	{
		kKickStyle = 0,
		kOnOffStyle
	};

	CTextButton(const CRect& size, IControlListener* listener = nullptr, int32_t tag = -1,
				UTF8StringPtr title = nullptr, Style style = kKickStyle);
	~CTextButton() override;

	void setTextColor(const CColor& c) { textColor = c; repaint(); }
	void setTextColorHighlighted(const CColor& c) { textColorHighlighted = c; repaint(); }
	void setFrameColor(const CColor& c) { frameColor = c; repaint(); }
	void setFrameColorHighlighted(const CColor& c) { frameColorHighlighted = c; repaint(); }
	// Takes over the reference returned by CGradient::create.
	void setGradient(CGradient* g);
	void setGradientHighlighted(CGradient* g);

	void paint(juce::Graphics& g) override;
	void mouseDown(const juce::MouseEvent& e) override;
	void mouseDrag(const juce::MouseEvent& e) override;
	void mouseUp(const juce::MouseEvent& e) override;

private:
	juce::String title;
	Style style;
	CColor textColor = CColor(0, 0, 0);
	CColor textColorHighlighted = CColor(255, 255, 255);
	CColor frameColor = CColor(0, 0, 0);
	CColor frameColorHighlighted = CColor(0, 0, 0);
	CGradient* gradient = nullptr;
	CGradient* gradientHighlighted = nullptr;
	CCoord frameWidth = 1;
	CCoord roundRadius = 6;
	float fEntryState = 0.0f;
	bool editing = false;

	void updatePressed(const juce::MouseEvent& e);
};

class CCheckBox : public CControl
{
public:
	CCheckBox(const CRect& size, IControlListener* listener = nullptr, int32_t tag = -1,
			  UTF8StringPtr title = nullptr, CBitmap* bitmap = nullptr, int32_t style = 0);

	void setFontColor(const CColor& c) { fontColor = c; repaint(); }
	void setBoxFillColor(const CColor& c) { boxFillColor = c; repaint(); }
	void setBoxFrameColor(const CColor& c) { boxFrameColor = c; repaint(); }
	void setCheckMarkColor(const CColor& c) { checkMarkColor = c; repaint(); }

	void paint(juce::Graphics& g) override;
	void mouseDown(const juce::MouseEvent& e) override;
	void mouseDrag(const juce::MouseEvent& e) override;
	void mouseUp(const juce::MouseEvent& e) override;

private:
	juce::String title;
	int32_t style;
	CColor fontColor = CColor(255, 255, 255);
	CColor boxFillColor = CColor(255, 255, 255);
	CColor boxFrameColor = CColor(0, 0, 0);
	CColor checkMarkColor = CColor(255, 0, 0);
	float previousValue = 0.0f;
	bool hilight = false;
	bool editing = false;

	void updateHilight(const juce::MouseEvent& e);
};
