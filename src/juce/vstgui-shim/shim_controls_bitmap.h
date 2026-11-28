// Bitmap-based controls: CKnob, CHorizontalSlider, CMovieButton, CMovieBitmap.
// Ports of the VSTGUI 4.3 (macOS) controls. Included from vstgui_shim.h; do not include directly.
#pragma once

// VSTGUI's nested beginEdit/endEdit counting: the editor sees one pair per gesture.
class ShimEditCount
{
public:
	explicit ShimEditCount(CControl* c) : control(c) {}
	void begin() { if (++count == 1) control->beginEdit(); }
	void end() { if (--count == 0) control->endEdit(); }
	bool active() const { return count > 0; }

private:
	CControl* control;
	int count = 0;
};

class CKnob : public CControl
{
public:
	CKnob(const CRect& size, IControlListener* listener, int32_t tag, CBitmap* background,
		  CBitmap* handle, const CPoint& offset = CPoint(0, 0), int32_t drawStyle = 0);
	~CKnob() override;

	void paint(juce::Graphics& g) override;
	void mouseDown(const juce::MouseEvent& e) override;
	void mouseDrag(const juce::MouseEvent& e) override;
	void mouseUp(const juce::MouseEvent& e) override;
	void mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override;

private:
	CPoint valueToPoint() const;
	float valueFromPoint(const CPoint& p) const;
	void moved(CPoint where, int buttons);

	CBitmap* pHandle;
	CPoint offset;
	CCoord inset;
	float startAngle, rangeAngle;
	float zoomFactor;
	float wheelInc = 0.1f;
	float oldValue = 1.0f;
	ShimEditCount editing{this};

	CPoint firstPoint, lastPoint;
	float startValue = 0.0f;
	float entryValue = 0.0f;
	float range = 0.0f;
	float coef = 0.0f;
	int oldButton = 0;
	bool modeLinear = false;
	bool tracking = false;
};

class CSlider : public CControl
{
public:
	CSlider(const CRect& size, IControlListener* listener, int32_t tag, int32_t iMinPos, int32_t iMaxPos,
			CBitmap* handle, CBitmap* background, const CPoint& offset = CPoint(0, 0),
			const int32_t style = kLeft | kHorizontal);
	~CSlider() override;

	void setStyle(int32_t s) { style = s; repaint(); }

	void paint(juce::Graphics& g) override;
	void mouseDown(const juce::MouseEvent& e) override;
	void mouseDrag(const juce::MouseEvent& e) override;
	void mouseUp(const juce::MouseEvent& e) override;
	void mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override;

protected:
	void moved(CPoint where, int buttons);

	CBitmap* pHandle;
	CPoint offset;
	CPoint offsetHandle;
	int32_t style;
	CCoord widthOfSlider = 1, heightOfSlider = 1;
	CCoord rangeHandle = 0;
	CCoord minPos = 0;
	CCoord minTmp = 0, maxTmp = 0, widthControl = 0, heightControl = 0;
	float zoomFactor = 10.0f;
	float wheelInc = 0.1f;
	float oldValue = 1.0f;

	CCoord delta = 0;
	float oldVal = 0.0f;
	float startVal = 0.0f;
	int oldButton = 0;
	bool tracking = false;
	ShimEditCount editing{this};
};

class CHorizontalSlider : public CSlider
{
public:
	CHorizontalSlider(const CRect& size, IControlListener* listener, int32_t tag, int32_t iMinPos,
					  int32_t iMaxPos, CBitmap* handle, CBitmap* background,
					  const CPoint& offset = CPoint(0, 0), const int32_t style = kLeft)
		: CSlider(size, listener, tag, iMinPos, iMaxPos, handle, background, offset, style | kHorizontal) {}
};

class CMovieButton : public CControl
{
public:
	CMovieButton(const CRect& size, IControlListener* listener, int32_t tag, CBitmap* background,
				 const CPoint& offset = CPoint(0, 0));

	void paint(juce::Graphics& g) override;
	void mouseDown(const juce::MouseEvent& e) override;
	void mouseDrag(const juce::MouseEvent& e) override;
	void mouseUp(const juce::MouseEvent& e) override;

private:
	void moved(CPoint where);

	CPoint offset;
	CCoord heightOfOneImage;
	float oldValue = 1.0f;
	float entryState = 0.0f;
	ShimEditCount editing{this};
};

class CMovieBitmap : public CControl
{
public:
	CMovieBitmap(const CRect& size, IControlListener* listener, int32_t tag, CBitmap* background,
				 const CPoint& offset = CPoint(0, 0));

	void paint(juce::Graphics& g) override;

private:
	CPoint offset;
	CCoord heightOfOneImage;
	int32_t numSubPixmaps;
};
