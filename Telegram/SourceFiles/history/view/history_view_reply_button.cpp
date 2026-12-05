/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "history/view/history_view_reply_button.h"

#include "history/view/history_view_cursor_state.h"
#include "ui/chat/chat_style.h"
#include "ui/effects/ripple_animation.h"
#include "ui/painter.h"
#include "window/themes/window_theme.h"
#include "lang/lang_keys.h"
#include "styles/style_chat.h"
#include "styles/style_widgets.h"

#include <QtGui/QPen>

namespace HistoryView::ReplyButton {
namespace {

constexpr auto kToggleDuration = crl::time(120);
constexpr auto kButtonShowDelay = crl::time(0);
constexpr auto kButtonHideDelay = crl::time(300);

[[nodiscard]] float64 ScaleForState(ButtonState state) {
	switch (state) {
	case ButtonState::Hidden: return 0.;
	case ButtonState::Shown:
	case ButtonState::Active:
	case ButtonState::Inside: return 1.;
	}
	Unexpected("State in ReplyButton::ScaleForState.");
}

[[nodiscard]] float64 OpacityForScale(float64 scale) {
	return scale;
}

[[nodiscard]] QSize ComputeInnerSize() {
	return QSize(ComputeInnerWidth(), st::replyCornerHeight);
}

[[nodiscard]] QSize ComputeOuterSize() {
	return QRect(
		QPoint(),
		ComputeInnerSize()
	).marginsAdded(st::replyCornerShadow).size();
}

} // namespace

int ComputeInnerWidth() {
	struct Cached {
		QString text;
		int result = 0;
	};
	static auto cached = Cached();
	const auto &text = tr::lng_fast_reply(tr::now);
	if (cached.text != text) {
		const auto &padding = st::replyCornerTextPadding;
		const auto textWidth = st::msgDateTextStyle.font->width(text);
		cached.result = padding.left() + textWidth + padding.right();
		cached.text = text;
	}
	return cached.result;
}

Button::Button(
	Fn<void(QRect)> update,
	ButtonParameters parameters,
	Fn<void()> hide,
	QSize outer)
: _update(std::move(update))
, _finalScale(ScaleForState(_state))
, _collapsed(QPoint(), outer)
, _geometry(_collapsed)
, _hideTimer(hide) {
	applyParameters(parameters, nullptr);
}

Button::~Button() = default;

bool Button::isHidden() const {
	return (_state == ButtonState::Hidden)
		&& !_opacityAnimation.animating();
}

QRect Button::geometry() const {
	return _geometry;
}

float64 Button::currentScale() const {
	return _scaleAnimation.value(_finalScale);
}

float64 Button::currentOpacity() const {
	return _opacityAnimation.value(
		OpacityForScale(ScaleForState(_state)));
}

void Button::applyParameters(ButtonParameters parameters) {
	applyParameters(std::move(parameters), _update);
}

void Button::applyParameters(
		ButtonParameters parameters,
		Fn<void(QRect)> update) {
	const auto shift = parameters.center - _collapsed.center();
	_collapsed = _collapsed.translated(shift);
	updateGeometry(update);
	applyState(ButtonState::Shown, update);
	if (parameters.outside) {
		_hideTimer.callOnce(kButtonHideDelay);
	} else {
		_hideTimer.cancel();
	}
}

void Button::updateGeometry(Fn<void(QRect)> update) {
	if (_geometry != _collapsed) {
		if (update) {
			update(_geometry);
		}
		_geometry = _collapsed;
		if (update) {
			update(_geometry);
		}
	}
}

void Button::applyState(ButtonState state) {
	applyState(state, _update);
}

void Button::applyState(ButtonState state, Fn<void(QRect)> update) {
	if (state == ButtonState::Hidden) {
		_hideTimer.cancel();
	}
	updateGeometry(update);
	if (_state == state) {
		return;
	}
	const auto finalScale = ScaleForState(state);
	_opacityAnimation.start(
		[=] { _update(_geometry); },
		OpacityForScale(ScaleForState(_state)),
		OpacityForScale(ScaleForState(state)),
		kToggleDuration,
		anim::sineInOut);
	if (state != ButtonState::Hidden && _finalScale != finalScale) {
		_scaleAnimation.start(
			[=] { _update(_geometry); },
			_finalScale,
			finalScale,
			kToggleDuration,
			anim::sineInOut);
		_finalScale = finalScale;
	}
	_state = state;
}

Manager::Manager(Fn<void(QRect)> buttonUpdate)
: _outer(ComputeOuterSize())
, _inner(QRect(QPoint(), ComputeInnerSize()))
, _cachedRound(
	ComputeInnerSize(),
	st::replyCornerShadow,
	ComputeInnerSize().height())
, _buttonShowTimer([=] { showButtonDelayed(); })
, _buttonUpdate(std::move(buttonUpdate))
, _text(st::msgDateTextStyle.font->width(tr::lng_fast_reply(tr::now))) {
	_text.setText(st::msgDateTextStyle, tr::lng_fast_reply(tr::now));
	_inner.translate(
		QRect(QPoint(), _outer).center() - _inner.center());
}

Manager::~Manager() = default;

void Manager::updateButton(ButtonParameters parameters) {
	const auto contextChanged = (_buttonContext != parameters.context);
	if (contextChanged) {
		if (_button) {
			_button->applyState(ButtonState::Hidden);
			_buttonHiding.push_back(std::move(_button));
		}
		_buttonShowTimer.cancel();
		_scheduledParameters = std::nullopt;
		_ripple = nullptr;
	}
	_buttonContext = parameters.context;
	_lastPointer = parameters.pointer;
	if (parameters.link) {
		_link = parameters.link;
	}
	if (!_buttonContext) {
		return;
	} else if (_button) {
		_button->applyParameters(parameters);
		return;
	} else if (parameters.outside) {
		_buttonShowTimer.cancel();
		_scheduledParameters = std::nullopt;
		return;
	}
	const auto globalPositionChanged = _scheduledParameters
		&& (_scheduledParameters->globalPointer
			!= parameters.globalPointer);
	const auto positionChanged = _scheduledParameters
		&& (_scheduledParameters->pointer != parameters.pointer);
	_scheduledParameters = parameters;
	if ((_buttonShowTimer.isActive() && positionChanged)
		|| globalPositionChanged) {
		_buttonShowTimer.callOnce(kButtonShowDelay);
	}
}

void Manager::showButtonDelayed() {
	clearAppearAnimations();
	_button = std::make_unique<Button>(
		_buttonUpdate,
		*_scheduledParameters,
		[=] { updateButton({}); },
		_outer);
}

void Manager::paint(QPainter &p, const PaintContext &context) {
	removeStaleButtons();
	for (const auto &button : _buttonHiding) {
		paintButton(p, context, button.get());
	}
	if (const auto current = _button.get()) {
		if (context.gestureHorizontal.ratio) {
			current->applyState(ButtonState::Hidden);
			_buttonHiding.push_back(std::move(_button));
		}
		paintButton(p, context, current);
	}
}

void Manager::paintButton(
		QPainter &p,
		const PaintContext &context,
		not_null<Button*> button) {
	const auto geometry = button->geometry();
	if (!context.clip.intersects(geometry)) {
		return;
	}
	constexpr auto kFramesCount = Ui::RoundAreaWithShadow::kFramesCount;
	const auto scale = button->currentScale();
	const auto scaleMin = ScaleForState(ButtonState::Hidden);
	const auto scaleMax = ScaleForState(ButtonState::Shown);
	const auto progress = (scale - scaleMin) / (scaleMax - scaleMin);
	const auto frame = int(
		base::SafeRound(progress * (kFramesCount - 1)));
	const auto useScale = scaleMin
		+ (frame / float64(kFramesCount - 1))
			* (scaleMax - scaleMin);
	paintButton(p, context, button, frame, useScale);
}

void Manager::paintButton(
		QPainter &p,
		const PaintContext &context,
		not_null<Button*> button,
		int frameIndex,
		float64 scale) {
	const auto opacity = button->currentOpacity();
	if (opacity == 0.) {
		return;
	}
	const auto geometry = button->geometry();
	const auto position = geometry.topLeft();
	if (opacity != 1.) {
		p.setOpacity(opacity);
	}
	const auto shadow = context.st->shadowFg()->c;
	const auto background = context.st->windowBg()->c;
	_cachedRound.setShadowColor(shadow);
	_cachedRound.setBackgroundColor(background);
	const auto radius = _inner.height() / 2.;
	const auto frame = _cachedRound.validateFrame(
		frameIndex,
		scale,
		radius);
	p.drawImage(position, *frame.image, frame.rect);

	if (_ripple && !_ripple->empty() && _button && button == _button.get()) {
		const auto color = context.st->windowBgOver()->c;
		_ripple->paint(
			p,
			position.x() + _inner.x(),
			position.y() + _inner.y(),
			_inner.width(),
			&color);
		if (_ripple->empty()) {
			_ripple.reset();
		}
	}

	const auto textLeft = position.x()
		+ _inner.x()
		+ st::replyCornerTextPadding.left();
	const auto textTop = position.y()
		+ _inner.y()
		+ (_inner.height() - st::msgDateTextStyle.font->height) / 2;
	const auto &incomingStyle = context.st->messageStyle(false, false);
	p.setPen(incomingStyle.msgDateFg);
	p.setFont(st::msgDateTextStyle.font);
	_text.draw(p, {
		.position = QPoint(textLeft, textTop),
		.availableWidth = _text.maxWidth(),
	});
	if (opacity != 1.) {
		p.setOpacity(1.);
	}
}

TextState Manager::buttonTextState(QPoint position) const {
	if (overCurrentButton(position)) {
		auto result = TextState(nullptr, _link);
		result.itemId = _buttonContext;
		return result;
	}
	return {};
}

bool Manager::overCurrentButton(QPoint position) const {
	if (!_button) {
		return false;
	}
	return buttonInner().contains(position);
}

QMargins Manager::innerMargins() const {
	return {
		_inner.x(),
		_inner.y(),
		_outer.width() - _inner.x() - _inner.width(),
		_outer.height() - _inner.y() - _inner.height(),
	};
}

QRect Manager::buttonInner() const {
	return buttonInner(_button.get());
}

QRect Manager::buttonInner(not_null<Button*> button) const {
	return button->geometry().marginsRemoved(innerMargins());
}

void Manager::remove(FullMsgId context) {
	if (_buttonContext == context) {
		_buttonContext = {};
		_button = nullptr;
		_ripple = nullptr;
	}
}

void Manager::clickHandlerPressedChanged(
		const ClickHandlerPtr &action,
		bool pressed) {
	if (action != _link || !_button) {
		return;
	}
	if (pressed) {
		const auto inner = buttonInner();
		if (!_ripple) {
			const auto mask = Ui::RippleAnimation::RoundRectMask(
				inner.size(),
				inner.height() / 2);
			_ripple = std::make_unique<Ui::RippleAnimation>(
				st::defaultRippleAnimation,
				mask,
				[=] { if (_button) _buttonUpdate(_button->geometry()); });
		}
		_ripple->add(_lastPointer - inner.topLeft());
	} else if (_ripple) {
		_ripple->lastStop();
	}
}

void Manager::removeStaleButtons() {
	_buttonHiding.erase(
		ranges::remove_if(_buttonHiding, &Button::isHidden),
		end(_buttonHiding));
}

void Manager::clearAppearAnimations() {
	for (const auto &button : base::take(_buttonHiding)) {
		if (!button->isHidden()) {
			button->repaint();
		}
	}
}

} // namespace HistoryView::ReplyButton

namespace HistoryView::TranslateButton {
namespace {

constexpr auto kFadeDuration = crl::time(130);
constexpr auto kHoverDuration = crl::time(120);
constexpr auto kHideDelay = crl::time(320);

[[nodiscard]] QString LabelForMode(Mode mode) {
	switch (mode) {
	case Mode::Translate: return u"\u7ffb\u8bd1"_q;
	case Mode::Loading: return u"..."_q;
	case Mode::Original: return u"\u539f\u6587"_q;
	}
	return u"\u7ffb\u8bd1"_q;
}

[[nodiscard]] QRect CenteredRect(QPoint center, QSize size) {
	return QRect(
		center.x() - size.width() / 2,
		center.y() - size.height() / 2,
		size.width(),
		size.height());
}

} // namespace

QSize ComputeButtonSize(Mode mode) {
	const auto text = LabelForMode(mode);
	const auto textWidth = st::msgDateTextStyle.font->width(text);
	const auto width = std::max(38, textWidth + 18);
	return QSize(width, st::replyCornerHeight);
}

Manager::Manager(Fn<void(QRect)> buttonUpdate)
: _buttonUpdate(std::move(buttonUpdate))
, _hideTimer([=] { startHide(); }) {
}

Manager::~Manager() = default;

void Manager::updateButton(ButtonParameters parameters) {
	const auto contextChanged = (_context != parameters.context);
	if (contextChanged) {
		if (_current) {
			startHide();
		}
		_hideTimer.cancel();
		_ripple = nullptr;
	}
	_context = parameters.context;
	_lastPointer = parameters.pointer;
	if (parameters.link) {
		_link = parameters.link;
	}
	if (!_context) {
		_hideTimer.cancel();
		if (_current) {
			startHide();
		}
		return;
	}
	const auto size = ComputeButtonSize(parameters.mode);
	const auto rect = CenteredRect(parameters.center, size);
	if (!_current) {
		if (parameters.outside) {
			return;
		}
		auto entry = std::make_unique<Entry>();
		entry->context = _context;
		entry->geometry = rect;
		entry->mode = parameters.mode;
		entry->targetOpacity = 1.;
		const auto raw = entry.get();
		entry->opacityAnimation.start(
			[=] { _buttonUpdate(raw->geometry.marginsAdded(QMargins(2, 2, 2, 2))); },
			0.,
			1.,
			kFadeDuration,
			anim::sineInOut);
		_current = std::move(entry);
	} else {
		const auto oldRect = _current->geometry;
		const auto modeChanged = (_current->mode != parameters.mode);
		_current->mode = parameters.mode;
		if (oldRect != rect) {
			_buttonUpdate(oldRect.marginsAdded(QMargins(2, 2, 2, 2)));
			_current->geometry = rect;
			_buttonUpdate(rect.marginsAdded(QMargins(2, 2, 2, 2)));
		} else if (modeChanged) {
			_buttonUpdate(rect.marginsAdded(QMargins(2, 2, 2, 2)));
		}
		if (_current->hiding) {
			_current->hiding = false;
			_current->targetOpacity = 1.;
			const auto raw = _current.get();
			_current->opacityAnimation.start(
				[=] { _buttonUpdate(raw->geometry.marginsAdded(QMargins(2, 2, 2, 2))); },
				_current->opacityAnimation.value(0.),
				1.,
				kFadeDuration,
				anim::sineInOut);
		}
	}

	const auto over = _current->geometry.contains(parameters.pointer);
	if (_current->hovered != over) {
		_current->hovered = over;
		const auto raw = _current.get();
		_current->hoverAnimation.start(
			[=] { _buttonUpdate(raw->geometry.marginsAdded(QMargins(2, 2, 2, 2))); },
			over ? 0. : 1.,
			over ? 1. : 0.,
			kHoverDuration,
			anim::sineInOut);
	}
	if (parameters.outside && !over) {
		if (!_hideTimer.isActive()) {
			_hideTimer.callOnce(kHideDelay);
		}
	} else {
		_hideTimer.cancel();
	}
}

void Manager::refreshMode(FullMsgId context, Mode mode) {
	if (!_current || _current->context != context) {
		return;
	}
	const auto oldRect = _current->geometry;
	const auto newSize = ComputeButtonSize(mode);
	const auto newRect = CenteredRect(oldRect.center(), newSize);
	_current->mode = mode;
	_current->geometry = newRect;
	_buttonUpdate(oldRect.united(newRect).marginsAdded(QMargins(2, 2, 2, 2)));
}

void Manager::startHide() {
	if (!_current) {
		return;
	}
	auto hiding = std::move(_current);
	hiding->hiding = true;
	hiding->targetOpacity = 0.;
	const auto raw = hiding.get();
	const auto from = hiding->opacityAnimation.value(1.);
	hiding->opacityAnimation.start(
		[=] { _buttonUpdate(raw->geometry.marginsAdded(QMargins(2, 2, 2, 2))); },
		from,
		0.,
		kFadeDuration,
		anim::sineInOut);
	_hiding.push_back(std::move(hiding));
	_ripple = nullptr;
}

void Manager::removeStale() {
	_hiding.erase(
		ranges::remove_if(_hiding, [](const std::unique_ptr<Entry> &entry) {
			return entry->hiding
				&& !entry->opacityAnimation.animating()
				&& (entry->opacityAnimation.value(0.) <= 0.001);
		}),
		end(_hiding));
}

void Manager::paint(QPainter &p, const PaintContext &context) {
	removeStale();
	for (const auto &entry : _hiding) {
		paintEntry(p, context, *entry);
	}
	if (_current) {
		if (context.gestureHorizontal.ratio) {
			startHide();
		} else {
			paintEntry(p, context, *_current);
		}
	}
}

void Manager::paintEntry(
		QPainter &p,
		const PaintContext &context,
		Entry &entry) {
	const auto rect = entry.geometry;
	if (!context.clip.intersects(rect.marginsAdded(QMargins(2, 2, 2, 2)))) {
		return;
	}
	const auto baseOpacity = entry.opacityAnimation.value(entry.targetOpacity);
	if (baseOpacity <= 0.001) {
		return;
	}
	const auto hover = entry.hoverAnimation.value(entry.hovered ? 1. : 0.);
	const auto alpha = baseOpacity * (0.62 + 0.34 * hover);
	const auto dark = Window::Theme::IsNightMode();
	const auto translated = (entry.mode == Mode::Original);

	p.save();
	PainterHighQualityEnabler hq(p);
	p.setOpacity(p.opacity() * alpha);

	const auto radius = rect.height() / 2.;
	const auto fill = dark
		? (translated
			? QColor(0x4a, 0x32, 0x7d, 232)
			: QColor(0x26, 0x20, 0x38, 220))
		: (translated
			? QColor(0xec, 0xe5, 0xf9, 238)
			: QColor(0xff, 0xff, 0xff, 224));
	const auto border = dark
		? QColor(0xc4, 0xa3, 0xff, translated ? 168 : (hover > 0.5 ? 150 : 108))
		: QColor(0x7c, 0x4d, 0xdb, translated ? 148 : (hover > 0.5 ? 136 : 96));

	const auto rf = QRectF(rect).adjusted(0.5, 0.5, -0.5, -0.5);
	p.setBrush(fill);
	p.setPen(QPen(border, 1.));
	p.drawRoundedRect(rf, radius - 0.5, radius - 0.5);

	if (_ripple
		&& !_ripple->empty()
		&& _current
		&& (&entry == _current.get())) {
		const auto color = dark
			? QColor(0xc4, 0xa3, 0xff, 64)
			: QColor(0x7c, 0x4d, 0xdb, 48);
		_ripple->paint(p, rect.x(), rect.y(), rect.width(), &color);
		if (_ripple->empty()) {
			_ripple.reset();
		}
	}

	const auto textColor = dark
		? (translated ? QColor(0xff, 0xff, 0xff) : QColor(0xe8, 0xe0, 0xff))
		: (translated ? QColor(0x4a, 0x31, 0x8a) : QColor(0x5b, 0x3f, 0xa6));
	p.setPen(textColor);
	p.setFont(st::msgDateTextStyle.font);
	p.drawText(rect, Qt::AlignCenter, LabelForMode(entry.mode));

	p.restore();
}

TextState Manager::buttonTextState(QPoint position) const {
	if (_current && _current->geometry.contains(position)) {
		auto result = TextState(nullptr, _link);
		result.itemId = _current->context;
		return result;
	}
	return {};
}

void Manager::remove(FullMsgId context) {
	if (_context == context) {
		_context = {};
		_current = nullptr;
		_ripple = nullptr;
		_hideTimer.cancel();
	}
}

void Manager::clickHandlerPressedChanged(
		const ClickHandlerPtr &action,
		bool pressed) {
	if (action != _link || !_current) {
		return;
	}
	if (pressed) {
		const auto inner = _current->geometry;
		if (!_ripple) {
			const auto mask = Ui::RippleAnimation::RoundRectMask(
				inner.size(),
				inner.height() / 2);
			_ripple = std::make_unique<Ui::RippleAnimation>(
				st::defaultRippleAnimation,
				mask,
				[=] {
					if (_current) {
						_buttonUpdate(_current->geometry);
					}
				});
		}
		_ripple->add(_lastPointer - inner.topLeft());
	} else if (_ripple) {
		_ripple->lastStop();
	}
}

} // namespace HistoryView::TranslateButton
