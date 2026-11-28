#include "vstgui_shim.h"

namespace
{
// VSTGUI CButtonState bits, as delivered by the Cocoa frame.
constexpr int kLButtonBit = 1 << 0;
constexpr int kShiftBit = 1 << 4;
constexpr int kControlBit = 1 << 5; // Command on macOS
constexpr int kAltBit = 1 << 6;
constexpr int kAppleBit = 1 << 7;   // Control on macOS
constexpr int kModifierMask = kShiftBit | kControlBit | kAltBit | kAppleBit;
constexpr int kZoomModifier = kShiftBit;
constexpr int kDefaultValueModifier = kControlBit;

constexpr float kCKnobRange = 200.0f;
constexpr double kPI = 3.14159265358979323846;
constexpr double k2PI = 2.0 * kPI;

int mapButtons(const juce::ModifierKeys& m)
{
	int b = 0;
	if (m.isLeftButtonDown()) b |= kLButtonBit;
	if (m.isShiftDown()) b |= kShiftBit;
	if (m.isCommandDown()) b |= kControlBit;
	if (m.isAltDown()) b |= kAltBit;
	if (m.isCtrlDown()) b |= kAppleBit;
	return b;
}

// Position in VSTGUI terms: relative to the parent container.
CPoint mapWhere(const CView& v, const juce::MouseEvent& e)
{
	return CPoint(e.position.x + v.getViewSize().left, e.position.y + v.getViewSize().top);
}

juce::Rectangle<int> localRect(const CView& v)
{
	return juce::Rectangle<int>(0, 0, v.getWidth(), v.getHeight());
}

float normalized(const CControl& c)
{
	return (c.getValue() - c.getMin()) / (c.getMax() - c.getMin());
}

void setNormalized(CControl& c, float v)
{
	v = juce::jlimit(0.0f, 1.0f, v);
	c.setValue((c.getMax() - c.getMin()) * v + c.getMin());
}

// CControl::checkDefaultValue (non-iOS): a plain left click with only the default-value modifier.
bool checkDefaultValue(CControl& c, ShimEditCount& editing, int buttons)
{
	if ((buttons & kLButtonBit) && (buttons & kModifierMask) == kDefaultValueModifier)
	{
		const float def = c.getDefaultValue();
		if (def != c.getValue())
		{
			editing.begin();
			c.setValue(juce::jlimit(c.getMin(), c.getMax(), def));
			c.valueChanged();
			editing.end();
		}
		return true;
	}
	return false;
}

// Converts a JUCE wheel event to the NSEvent line delta that VSTGUI's onWheel receives.
// VSTGUI flips the sign when the device direction is inverted; JUCE reports it raw plus isReversed.
float wheelDistance(float jucePart, const juce::MouseWheelDetails& w)
{
	const float scale = w.isSmooth ? 512.0f / 10.0f : 256.0f / 10.0f;
	float d = jucePart * scale;
	return w.isReversed ? -d : d;
}

// CView::onWheel(axis) dispatch: the X axis is negated unless shift is held.
template <typename Fn>
void dispatchWheel(const juce::MouseEvent& e, const juce::MouseWheelDetails& w, Fn&& onWheel)
{
	const int buttons = mapButtons(e.mods);
	if (w.deltaX != 0.0f)
	{
		float d = wheelDistance(w.deltaX, w);
		onWheel(!(buttons & kShiftBit) ? -d : d, buttons);
	}
	if (w.deltaY != 0.0f)
		onWheel(wheelDistance(w.deltaY, w), buttons);
}
} // namespace

// ---------------------------------------------------------------------------
// CKnob
// ---------------------------------------------------------------------------

CKnob::CKnob(const CRect& size, IControlListener* l, int32_t t, CBitmap* bg, CBitmap* handle, const CPoint& off, int32_t)
	: CControl(size, l, t, bg), pHandle(handle), offset(off), inset(3),
	  startAngle((float)(3.f * kPI / 4.f)), rangeAngle((float)(3.f * kPI / 2.f)), zoomFactor(1.5f)
{
	if (pHandle)
	{
		pHandle->remember();
		inset = (CCoord)((float)pHandle->getWidth() / 2.f + 2.5f);
	}
}

CKnob::~CKnob() { if (pHandle) pHandle->forget(); }

CPoint CKnob::valueToPoint() const
{
	float alpha = (value - getMin()) / (getMax() - getMin());
	alpha = startAngle + alpha * rangeAngle;

	const CPoint c(viewSize.getWidth() / 2., viewSize.getHeight() / 2.);
	const double xradius = c.x - inset;
	const double yradius = c.y - inset;
	return CPoint((CCoord)(c.x + cosf(alpha) * xradius + 0.5f), (CCoord)(c.y + sinf(alpha) * yradius + 0.5f));
}

float CKnob::valueFromPoint(const CPoint& point) const
{
	float v;
	const double d = rangeAngle * 0.5;
	const double a = startAngle + d;
	const CPoint c(viewSize.getWidth() / 2., viewSize.getHeight() / 2.);
	const double xradius = c.x - inset;
	const double yradius = c.y - inset;
	const double dx = (point.x - c.x) / xradius;
	const double dy = (point.y - c.y) / yradius;
	double alpha = std::atan2(dy, dx) - a;
	while (alpha >= kPI) alpha -= k2PI;
	while (alpha < -kPI) alpha += k2PI;
	if (d < 0.0) alpha = -alpha;
	if (alpha > d)
		v = getMax();
	else if (alpha < -d)
		v = getMin();
	else
		v = float(0.5 + alpha / rangeAngle);
	v *= (getMax() - getMin());
	return v;
}

void CKnob::paint(juce::Graphics& g)
{
	if (pBackground)
		pBackground->draw(g, localRect(*this), offset);

	if (pHandle)
	{
		CPoint where = valueToPoint();
		const CCoord width = pHandle->getWidth();
		const CCoord height = pHandle->getHeight();
		where.x = std::floor(where.x - width / 2);
		where.y = std::floor(where.y - height / 2);
		pHandle->draw(g, juce::Rectangle<int>((int)where.x, (int)where.y, (int)width, (int)height));
	}
	oldValue = value;
}

void CKnob::mouseDown(const juce::MouseEvent& e)
{
	tracking = false;
	const int buttons = mapButtons(e.mods);
	if (!(buttons & kLButtonBit))
		return;
	const CPoint where = mapWhere(*this, e);

	editing.begin();
	if (checkDefaultValue(*this, editing, buttons))
	{
		editing.end();
		return;
	}
	tracking = true;

	firstPoint = where;
	lastPoint = CPoint(-1, -1);
	startValue = oldValue;
	modeLinear = false;
	entryValue = value;
	range = kCKnobRange;
	coef = (getMax() - getMin()) / range;
	oldButton = buttons;

	int32_t mode = kCircularMode;
	const int32_t newMode = getEditor() ? getEditor()->getKnobMode() : (int32_t)kLinearMode;
	if (newMode == kLinearMode)
	{
		if (!(buttons & kAltBit))
			mode = newMode;
	}
	else if (buttons & kAltBit)
	{
		mode = kLinearMode;
	}

	if (mode == kLinearMode)
	{
		if (buttons & kZoomModifier)
			range *= zoomFactor;
		lastPoint = where;
		modeLinear = true;
		coef = (getMax() - getMin()) / range;
	}
	else
	{
		startValue = valueFromPoint(CPoint(where.x - viewSize.left, where.y - viewSize.top));
		lastPoint = where;
	}
	moved(where, buttons);
}

void CKnob::mouseDrag(const juce::MouseEvent& e)
{
	if (tracking)
		moved(mapWhere(*this, e), mapButtons(e.mods));
}

void CKnob::mouseUp(const juce::MouseEvent&)
{
	if (tracking)
	{
		tracking = false;
		editing.end();
	}
}

void CKnob::moved(CPoint where, int buttons)
{
	if (!editing.active())
		return;
	const float middle = (getMax() - getMin()) * 0.5f;
	if (where.x == lastPoint.x && where.y == lastPoint.y)
		return;
	lastPoint = where;

	float v;
	if (modeLinear)
	{
		const CCoord diff = (firstPoint.y - where.y) + (where.x - firstPoint.x);
		if (buttons != oldButton)
		{
			range = kCKnobRange;
			if (buttons & kZoomModifier)
				range *= zoomFactor;
			const float coef2 = (getMax() - getMin()) / range;
			entryValue += (float)(diff * (coef - coef2));
			coef = coef2;
			oldButton = buttons;
		}
		v = (float)(entryValue + diff * coef);
	}
	else
	{
		v = valueFromPoint(CPoint(where.x - viewSize.left, where.y - viewSize.top));
		if (startValue - v > middle)
			v = getMax();
		else if (v - startValue > middle)
			v = getMin();
		else
			startValue = v;
	}
	value = juce::jlimit(getMin(), getMax(), v);

	if (value != oldValue)
	{
		valueChanged();
		oldValue = value;
		repaint();
	}
}

void CKnob::mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
	dispatchWheel(e, w, [this](float distance, int buttons) {
		float v = normalized(*this);
		if (buttons & kZoomModifier)
			v += 0.1f * distance * wheelInc;
		else
			v += distance * wheelInc;
		const float before = value;
		setNormalized(*this, v);
		if (value != before)
		{
			repaint();
			editing.begin();
			valueChanged();
			editing.end();
		}
	});
}

// ---------------------------------------------------------------------------
// CSlider
// ---------------------------------------------------------------------------

CSlider::CSlider(const CRect& size, IControlListener* l, int32_t t, int32_t iMinPos, int32_t iMaxPos, CBitmap* handle, CBitmap* bg, const CPoint& off, const int32_t s)
	: CControl(size, l, t, bg), pHandle(handle), offset(off), style(s)
{
	if (pHandle)
	{
		pHandle->remember();
		widthOfSlider = pHandle->getWidth();
		heightOfSlider = pHandle->getHeight();
	}
	widthControl = viewSize.getWidth();
	heightControl = viewSize.getHeight();
	if (style & kHorizontal)
		minPos = iMinPos - viewSize.left;
	else
		minPos = iMinPos - viewSize.top;
	rangeHandle = (CCoord)iMaxPos - iMinPos;

	offsetHandle = CPoint(0, 0);
	if (style & kHorizontal)
	{
		minTmp = offsetHandle.x + minPos;
		maxTmp = minTmp + rangeHandle + widthOfSlider;
	}
	else
	{
		minTmp = offsetHandle.y + minPos;
		maxTmp = minTmp + rangeHandle + heightOfSlider;
	}
}

CSlider::~CSlider() { if (pHandle) pHandle->forget(); }

void CSlider::paint(juce::Graphics& g)
{
	if (pBackground)
	{
		const juce::Rectangle<int> r(0, 0, juce::roundToInt(widthControl), juce::roundToInt(heightControl));
		pBackground->draw(g, r, offset);
	}

	if (pHandle)
	{
		float normValue = normalized(*this);
		if (style & kRight || style & kBottom)
			normValue = 1.f - normValue;

		CRect rectNew;
		if (style & kHorizontal)
		{
			rectNew.top = offsetHandle.y;
			rectNew.bottom = rectNew.top + heightOfSlider;
			rectNew.left = offsetHandle.x + std::floor(normValue * rangeHandle);
			rectNew.left = (rectNew.left < minTmp) ? minTmp : rectNew.left;
			rectNew.right = rectNew.left + widthOfSlider;
			rectNew.right = (rectNew.right > maxTmp) ? maxTmp : rectNew.right;
		}
		else
		{
			rectNew.left = offsetHandle.x;
			rectNew.right = rectNew.left + widthOfSlider;
			rectNew.top = offsetHandle.y + std::floor(normValue * rangeHandle);
			rectNew.top = (rectNew.top < minTmp) ? minTmp : rectNew.top;
			rectNew.bottom = rectNew.top + heightOfSlider;
			rectNew.bottom = (rectNew.bottom > maxTmp) ? maxTmp : rectNew.bottom;
		}
		pHandle->draw(g, rectNew.toJuce());
	}
	oldValue = value;
}

void CSlider::mouseDown(const juce::MouseEvent& e)
{
	tracking = false;
	const int buttons = mapButtons(e.mods);
	if (!(buttons & kLButtonBit))
		return;
	const CPoint where = mapWhere(*this, e);

	// calculateDelta, kFreeClickMode
	delta = ((style & kHorizontal) ? viewSize.left + offsetHandle.x : viewSize.top + offsetHandle.y);
	delta += ((style & kHorizontal) ? widthOfSlider : heightOfSlider) / 2 - 1;

	oldVal = getMin() - 1;
	oldButton = buttons;

	if (checkDefaultValue(*this, editing, buttons))
		return;

	startVal = value;
	editing.begin();
	tracking = true;
	if (buttons & kZoomModifier)
		return;
	moved(where, buttons);
}

void CSlider::mouseDrag(const juce::MouseEvent& e)
{
	if (tracking)
		moved(mapWhere(*this, e), mapButtons(e.mods));
}

void CSlider::mouseUp(const juce::MouseEvent&)
{
	if (tracking)
	{
		tracking = false;
		oldButton = 0;
		editing.end();
	}
}

void CSlider::moved(CPoint where, int buttons)
{
	if (!editing.active() || !(buttons & kLButtonBit))
		return;

	if (oldVal == getMin() - 1)
		oldVal = (value - getMin()) / (getMax() - getMin());
	if ((oldButton != buttons) && (buttons & kZoomModifier))
	{
		oldVal = (value - getMin()) / (getMax() - getMin());
		oldButton = buttons;
	}
	else if (!(buttons & kZoomModifier))
		oldVal = (value - getMin()) / (getMax() - getMin());

	float normValue;
	if (style & kHorizontal)
		normValue = (float)(where.x - delta) / (float)rangeHandle;
	else
		normValue = (float)(where.y - delta) / (float)rangeHandle;

	if (style & kRight || style & kBottom)
		normValue = 1.f - normValue;
	if (buttons & kZoomModifier)
		normValue = oldVal + ((normValue - oldVal) / zoomFactor);

	setNormalized(*this, normValue);
	if (value != oldValue)
	{
		valueChanged();
		oldValue = value;
		repaint();
	}
}

void CSlider::mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
	const bool inverse = ((style & kVertical) && (style & kTop)) || ((style & kHorizontal) && (style & kRight));
	dispatchWheel(e, w, [this, inverse](float distance, int buttons) {
		if (inverse)
			distance *= -1.f;
		float normValue = normalized(*this);
		if (buttons & kZoomModifier)
			normValue += 0.1f * distance * wheelInc;
		else
			normValue += distance * wheelInc;
		const float before = value;
		setNormalized(*this, normValue);
		if (value != before)
		{
			repaint();
			editing.begin();
			valueChanged();
			editing.end();
		}
	});
}

// ---------------------------------------------------------------------------
// CMovieButton
// ---------------------------------------------------------------------------

CMovieButton::CMovieButton(const CRect& size, IControlListener* l, int32_t t, CBitmap* bg, const CPoint& off)
	: CControl(size, l, t, bg), offset(off), heightOfOneImage(size.getHeight()) {}

void CMovieButton::paint(juce::Graphics& g)
{
	CPoint where(0, 0);
	if (value == getMax())
		where.y = heightOfOneImage;
	if (pBackground)
		pBackground->draw(g, localRect(*this), where);
	oldValue = value;
}

void CMovieButton::mouseDown(const juce::MouseEvent& e)
{
	if (!e.mods.isLeftButtonDown())
		return;
	entryState = value;
	editing.begin();
	moved(mapWhere(*this, e));
}

void CMovieButton::mouseDrag(const juce::MouseEvent& e)
{
	moved(mapWhere(*this, e));
}

void CMovieButton::mouseUp(const juce::MouseEvent&)
{
	if (editing.active())
		editing.end();
}

void CMovieButton::moved(CPoint where)
{
	if (!editing.active())
		return;
	if (where.x >= viewSize.left && where.y >= viewSize.top && where.x <= viewSize.right && where.y <= viewSize.bottom)
		value = (entryState == getMax()) ? getMin() : getMax();
	else
		value = entryState;
	if (value != oldValue)
	{
		valueChanged();
		oldValue = value;
		repaint();
	}
}

// ---------------------------------------------------------------------------
// CMovieBitmap
// ---------------------------------------------------------------------------

CMovieBitmap::CMovieBitmap(const CRect& size, IControlListener* l, int32_t t, CBitmap* bg, const CPoint& off)
	: CControl(size, l, t, bg), offset(off), heightOfOneImage(size.getHeight()),
	  numSubPixmaps(bg ? (int32_t)(bg->getHeight() / size.getHeight()) : 0)
{
	setInterceptsMouseClicks(false, false);
}

void CMovieBitmap::paint(juce::Graphics& g)
{
	CPoint where(offset.x, offset.y);
	where.y += heightOfOneImage * (int32_t)(normalized(*this) * (numSubPixmaps - 1) + 0.5);
	if (pBackground)
		pBackground->draw(g, localRect(*this), where);
}
