// Kuromi UI & motion effects inspired by KuroGravity.
#include "ayu/ui/kuromi_fx.h"

#include "ayu/ayu_settings.h"
#include "ui/painter.h"
#include "window/themes/window_theme.h"

#include <QtGui/QBrush>
#include <QtGui/QColor>
#include <QtGui/QConicalGradient>
#include <QtGui/QLinearGradient>
#include <QtGui/QPen>

#include <algorithm>
#include <cmath>

namespace AyuUi::KuromiFx {
namespace {

[[nodiscard]] QPainterPath VariableRoundedRectPath(
		const QRectF &r,
		qreal tl,
		qreal tr,
		qreal bl,
		qreal br) {
	const auto maxRx = r.width() * 0.5;
	const auto maxRy = r.height() * 0.5;
	const auto clampR = [&](qreal v) {
		return std::clamp(v, qreal(0.), std::min(maxRx, maxRy));
	};
	tl = clampR(tl);
	tr = clampR(tr);
	bl = clampR(bl);
	br = clampR(br);

	QPainterPath path;
	path.moveTo(r.left() + tl, r.top());
	path.lineTo(r.right() - tr, r.top());
	if (tr > 0.) {
		path.arcTo(
			QRectF(r.right() - 2. * tr, r.top(), 2. * tr, 2. * tr),
			90.,
			-90.);
	}
	path.lineTo(r.right(), r.bottom() - br);
	if (br > 0.) {
		path.arcTo(
			QRectF(r.right() - 2. * br, r.bottom() - 2. * br, 2. * br, 2. * br),
			0.,
			-90.);
	}
	path.lineTo(r.left() + bl, r.bottom());
	if (bl > 0.) {
		path.arcTo(
			QRectF(r.left(), r.bottom() - 2. * bl, 2. * bl, 2. * bl),
			270.,
			-90.);
	}
	path.lineTo(r.left(), r.top() + tl);
	if (tl > 0.) {
		path.arcTo(
			QRectF(r.left(), r.top(), 2. * tl, 2. * tl),
			180.,
			-90.);
	}
	path.closeSubpath();
	return path;
}

[[nodiscard]] QRectF DialogRowCardRect(QRect geometry, bool narrow) {
	const auto hInset = narrow ? 4. : 6.;
	return QRectF(geometry).adjusted(hInset, 2., -hInset, -2.);
}

} // namespace

bool IsEnabled() {
	return AyuSettings::getInstance().kuromiUiEffects();
}

bool IsDark() {
	return Window::Theme::IsNightMode();
}

QPainterPath DialogRowCardPath(QRect geometry, bool narrow) {
	QPainterPath path;
	const auto card = DialogRowCardRect(geometry, narrow);
	if (card.width() > 4. && card.height() > 4.) {
		path.addRoundedRect(card, 10., 10.);
	}
	return path;
}

void PaintDialogRowCard(
		QPainter &p,
		QRect geometry,
		bool active,
		bool selected,
		bool unread,
		bool narrow) {
	if (!active && !selected && !unread) {
		return;
	}
	const auto card = DialogRowCardRect(geometry, narrow);
	if (card.width() <= 6. || card.height() <= 6.) {
		return;
	}

	const auto dark = IsDark();
	p.save();
	PainterHighQualityEnabler hq(p);

	if (active) {
		QLinearGradient fillGrad(
			card.topLeft(),
			dark ? card.topRight() : card.bottomRight());
		if (dark) {
			fillGrad.setColorAt(0.0, QColor(0x4a, 0x32, 0x7d));
			fillGrad.setColorAt(0.55, QColor(0x38, 0x26, 0x5e));
			fillGrad.setColorAt(1.0, QColor(0x29, 0x1e, 0x47));
		} else {
			fillGrad.setColorAt(0.0, QColor(0x5c, 0x3f, 0xa8));
			fillGrad.setColorAt(0.58, QColor(0x6f, 0x4f, 0xc2));
			fillGrad.setColorAt(1.0, QColor(0x84, 0x61, 0xd4));
		}
		p.setPen(Qt::NoPen);
		p.setBrush(fillGrad);
		p.drawRoundedRect(card, 10., 10.);

		const auto rimColor = dark
			? QColor(0xc4, 0xa3, 0xff, 72)
			: QColor(0x4a, 0x31, 0x8a, 70);
		p.setBrush(Qt::NoBrush);
		p.setPen(QPen(rimColor, 1.));
		p.drawRoundedRect(card.adjusted(0.5, 0.5, -0.5, -0.5), 9.5, 9.5);

		const auto barInsetV = std::min(qreal(8.), card.height() * 0.2);
		const auto barRect = QRectF(
			card.left() + 1.5,
			card.top() + barInsetV,
			3.5,
			std::max(qreal(8.), card.height() - barInsetV * 2.));
		QLinearGradient barGrad(barRect.topLeft(), barRect.bottomLeft());
		if (dark) {
			barGrad.setColorAt(0.0, QColor(0xc4, 0xa3, 0xff));
			barGrad.setColorAt(1.0, QColor(0xf4, 0x72, 0xb6));
		} else {
			barGrad.setColorAt(0.0, QColor(0xff, 0xd6, 0xec));
			barGrad.setColorAt(1.0, QColor(0xf4, 0x72, 0xb6));
		}
		p.setPen(Qt::NoPen);
		p.setBrush(barGrad);
		p.drawRoundedRect(barRect, 1.75, 1.75);
	} else {
		const auto cardFill = selected
			? (dark ? QColor(0x94, 0x76, 0xe0, 34) : QColor(0x62, 0x46, 0xa8, 22))
			: (dark ? QColor(0xf4, 0x72, 0xb6, 18) : QColor(0xc9, 0x54, 0x92, 16));
		const auto cardRim = selected
			? (dark ? QColor(0xc4, 0xa3, 0xff, 34) : QColor(0x7c, 0x4d, 0xdb, 40))
			: (dark ? QColor(0xf4, 0x72, 0xb6, 38) : QColor(0xc9, 0x54, 0x92, 36));
		p.setBrush(cardFill);
		p.setPen(QPen(cardRim, 1.));
		p.drawRoundedRect(card.adjusted(0.5, 0.5, -0.5, -0.5), 9.5, 9.5);

		if (unread) {
			const auto barInsetV = std::min(qreal(10.), card.height() * 0.26);
			const auto barRect = QRectF(
				card.left() + 1.5,
				card.top() + barInsetV,
				2.5,
				std::max(qreal(8.), card.height() - barInsetV * 2.));
			QLinearGradient pillGrad(barRect.topLeft(), barRect.bottomLeft());
			if (dark) {
				pillGrad.setColorAt(0.0, QColor(0xf4, 0x72, 0xb6, 220));
				pillGrad.setColorAt(1.0, QColor(0xc4, 0xa3, 0xff, 195));
			} else {
				pillGrad.setColorAt(0.0, QColor(0xc9, 0x54, 0x92, 215));
				pillGrad.setColorAt(1.0, QColor(0x7c, 0x4d, 0xdb, 185));
			}
			p.setPen(Qt::NoPen);
			p.setBrush(pillGrad);
			p.drawRoundedRect(barRect, 1.25, 1.25);
		}
	}

	p.restore();
}

void PaintTranslateBarBackground(
		QPainter &p,
		QRect rect,
		bool active) {
	if (rect.width() <= 0 || rect.height() <= 0) {
		return;
	}

	const auto dark = IsDark();
	const auto r = QRectF(rect);
	p.save();
	PainterHighQualityEnabler hq(p);

	QLinearGradient bgGrad(r.topLeft(), r.topRight());
	if (dark) {
		if (active) {
			bgGrad.setColorAt(0.0, QColor(0x1f, 0x18, 0x33));
			bgGrad.setColorAt(0.5, QColor(0x2c, 0x20, 0x4d));
			bgGrad.setColorAt(1.0, QColor(0x1f, 0x18, 0x33));
		} else {
			bgGrad.setColorAt(0.0, QColor(0x1a, 0x16, 0x27));
			bgGrad.setColorAt(0.5, QColor(0x21, 0x1b, 0x33));
			bgGrad.setColorAt(1.0, QColor(0x1a, 0x16, 0x27));
		}
	} else {
		if (active) {
			bgGrad.setColorAt(0.0, QColor(0xef, 0xe7, 0xfc));
			bgGrad.setColorAt(0.5, QColor(0xf7, 0xec, 0xfa));
			bgGrad.setColorAt(1.0, QColor(0xef, 0xe7, 0xfc));
		} else {
			bgGrad.setColorAt(0.0, QColor(0xf6, 0xf1, 0xfc));
			bgGrad.setColorAt(0.5, QColor(0xfb, 0xf8, 0xfe));
			bgGrad.setColorAt(1.0, QColor(0xf6, 0xf1, 0xfc));
		}
	}
	p.fillRect(rect, bgGrad);

	if (active) {
		QLinearGradient topGlow(r.topLeft(), r.topRight());
		if (dark) {
			topGlow.setColorAt(0.0, QColor(0x73, 0x56, 0xba, 40));
			topGlow.setColorAt(0.32, QColor(0xc4, 0xa3, 0xff, 170));
			topGlow.setColorAt(0.68, QColor(0xf4, 0x72, 0xb6, 170));
			topGlow.setColorAt(1.0, QColor(0x73, 0x56, 0xba, 40));
		} else {
			topGlow.setColorAt(0.0, QColor(0x7c, 0x4d, 0xdb, 36));
			topGlow.setColorAt(0.32, QColor(0x7c, 0x4d, 0xdb, 145));
			topGlow.setColorAt(0.68, QColor(0xc9, 0x54, 0x92, 145));
			topGlow.setColorAt(1.0, QColor(0x7c, 0x4d, 0xdb, 36));
		}
		p.setPen(Qt::NoPen);
		p.setBrush(topGlow);
		p.drawRect(QRectF(r.left(), r.top(), r.width(), 1.5));
	}

	QLinearGradient bottomLine(r.bottomLeft(), r.bottomRight());
	if (dark) {
		bottomLine.setColorAt(0.0, QColor(0xc4, 0xa3, 0xff, 20));
		bottomLine.setColorAt(0.5, QColor(0xc4, 0xa3, 0xff, active ? 76 : 42));
		bottomLine.setColorAt(1.0, QColor(0xc4, 0xa3, 0xff, 20));
	} else {
		bottomLine.setColorAt(0.0, QColor(0x62, 0x46, 0xa8, 18));
		bottomLine.setColorAt(0.5, QColor(0x62, 0x46, 0xa8, active ? 62 : 34));
		bottomLine.setColorAt(1.0, QColor(0x62, 0x46, 0xa8, 18));
	}
	p.setPen(Qt::NoPen);
	p.setBrush(bottomLine);
	p.drawRect(QRectF(r.left(), r.bottom() - 1.0, r.width(), 1.0));

	p.restore();
}

void PaintTopBarAccent(
		QPainter &p,
		QRect rect) {
	if (rect.width() <= 8 || rect.height() <= 4) {
		return;
	}

	const auto dark = IsDark();
	const auto r = QRectF(rect);
	p.save();
	PainterHighQualityEnabler hq(p);

	QLinearGradient sheen(r.topLeft(), QPointF(r.left(), r.top() + r.height() * 0.58));
	if (dark) {
		sheen.setColorAt(0.0, QColor(0xc4, 0xa3, 0xff, 16));
		sheen.setColorAt(1.0, QColor(0xc4, 0xa3, 0xff, 0));
	} else {
		sheen.setColorAt(0.0, QColor(0xff, 0xff, 0xff, 44));
		sheen.setColorAt(1.0, QColor(0xff, 0xff, 0xff, 0));
	}
	p.setPen(Qt::NoPen);
	p.setBrush(sheen);
	p.drawRect(QRectF(r.left(), r.top(), r.width(), r.height() * 0.58));

	QLinearGradient hairline(r.bottomLeft(), r.bottomRight());
	if (dark) {
		hairline.setColorAt(0.0, QColor(0x82, 0x62, 0xd1, 0));
		hairline.setColorAt(0.25, QColor(0xc4, 0xa3, 0xff, 64));
		hairline.setColorAt(0.55, QColor(0xf4, 0x72, 0xb6, 72));
		hairline.setColorAt(0.85, QColor(0xc4, 0xa3, 0xff, 46));
		hairline.setColorAt(1.0, QColor(0x82, 0x62, 0xd1, 0));
	} else {
		hairline.setColorAt(0.0, QColor(0x62, 0x46, 0xa8, 0));
		hairline.setColorAt(0.25, QColor(0x7c, 0x4d, 0xdb, 56));
		hairline.setColorAt(0.55, QColor(0xc9, 0x54, 0x92, 62));
		hairline.setColorAt(0.85, QColor(0x7c, 0x4d, 0xdb, 40));
		hairline.setColorAt(1.0, QColor(0x62, 0x46, 0xa8, 0));
	}
	p.setBrush(hairline);
	p.drawRect(QRectF(r.left(), r.bottom() - 1.0, r.width(), 1.0));

	p.restore();
}

void PaintComposerGlow(
		QPainter &p,
		QRect full,
		bool roundedMode,
		int radius,
		bool focused,
		crl::time elapsedMs) {
	if (full.width() <= 24 || full.height() <= 16) {
		return;
	}

	const auto dark = IsDark();
	const auto frame = roundedMode
		? QRectF(full).adjusted(1.5, 1.5, -1.5, -1.5)
		: QRectF(full).adjusted(5., 3.5, -5., -3.5);
	const auto r = roundedMode
		? qreal(std::max(radius - 1, 6))
		: std::min(qreal(14.), frame.height() * 0.45);

	p.save();
	PainterHighQualityEnabler hq(p);

	if (!roundedMode) {
		const auto cardBg = dark
			? QColor(0x20, 0x1c, 0x2b, 215)
			: QColor(0xff, 0xff, 0xff, 225);
		p.setPen(Qt::NoPen);
		p.setBrush(cardBg);
		p.drawRoundedRect(frame, r, r);
	}

	if (!focused) {
		const auto idleEdge = dark
			? QColor(0xeb, 0xe2, 0xff, 30)
			: QColor(0x7c, 0x4d, 0xdb, 42);
		p.setBrush(Qt::NoBrush);
		p.setPen(QPen(idleEdge, 1.));
		p.drawRoundedRect(frame, r, r);
		p.restore();
		return;
	}

	const auto angle = std::fmod(double(elapsedMs) * 0.085, 360.0);
	QConicalGradient glowGrad(frame.center(), -angle);
	QConicalGradient haloGrad(frame.center(), -angle);
	if (dark) {
		glowGrad.setColorAt(0.00, QColor(0x82, 0x62, 0xd1, 235));
		glowGrad.setColorAt(0.28, QColor(0xc4, 0xa3, 0xff, 245));
		glowGrad.setColorAt(0.55, QColor(0xf4, 0x72, 0xb6, 235));
		glowGrad.setColorAt(0.80, QColor(0xa8, 0x55, 0xf7, 235));
		glowGrad.setColorAt(1.00, QColor(0x82, 0x62, 0xd1, 235));

		haloGrad.setColorAt(0.00, QColor(0x82, 0x62, 0xd1, 56));
		haloGrad.setColorAt(0.28, QColor(0xc4, 0xa3, 0xff, 72));
		haloGrad.setColorAt(0.55, QColor(0xf4, 0x72, 0xb6, 62));
		haloGrad.setColorAt(0.80, QColor(0xa8, 0x55, 0xf7, 56));
		haloGrad.setColorAt(1.00, QColor(0x82, 0x62, 0xd1, 56));
	} else {
		glowGrad.setColorAt(0.00, QColor(0x62, 0x46, 0xa8, 225));
		glowGrad.setColorAt(0.28, QColor(0x9b, 0x6b, 0xf2, 235));
		glowGrad.setColorAt(0.55, QColor(0xe0, 0x5c, 0x9e, 225));
		glowGrad.setColorAt(0.80, QColor(0x7c, 0x4d, 0xdb, 225));
		glowGrad.setColorAt(1.00, QColor(0x62, 0x46, 0xa8, 225));

		haloGrad.setColorAt(0.00, QColor(0x62, 0x46, 0xa8, 42));
		haloGrad.setColorAt(0.28, QColor(0xa8, 0x55, 0xf7, 56));
		haloGrad.setColorAt(0.55, QColor(0xf4, 0x72, 0xb6, 52));
		haloGrad.setColorAt(0.80, QColor(0x7c, 0x4d, 0xdb, 42));
		haloGrad.setColorAt(1.00, QColor(0x62, 0x46, 0xa8, 42));
	}

	p.setBrush(Qt::NoBrush);
	p.setPen(QPen(QBrush(haloGrad), 4.0, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
	p.drawRoundedRect(frame, r, r);

	p.setPen(QPen(QBrush(glowGrad), 1.6, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
	p.drawRoundedRect(frame, r, r);

	p.restore();
}

void PaintMessageBubbleOverlay(
		QPainter &p,
		QRect geometry,
		int radiusTopLeft,
		int radiusTopRight,
		int radiusBottomLeft,
		int radiusBottomRight,
		bool outbg,
		bool isPattern,
		bool isPartialSlice) {
	if (isPartialSlice || geometry.width() <= 8 || geometry.height() <= 8) {
		return;
	}

	const auto dark = IsDark();
	const auto rect = QRectF(geometry);
	const auto fillPath = VariableRoundedRectPath(
		rect,
		radiusTopLeft,
		radiusTopRight,
		radiusBottomLeft,
		radiusBottomRight);

	p.save();
	PainterHighQualityEnabler hq(p);

	if (outbg && !isPattern) {
		QLinearGradient sheen(rect.topLeft(), rect.bottomRight());
		if (dark) {
			sheen.setColorAt(0.0, QColor(0x9b, 0x73, 0xf5, 42));
			sheen.setColorAt(0.52, QColor(0x73, 0x56, 0xba, 8));
			sheen.setColorAt(1.0, QColor(0x1b, 0x11, 0x33, 50));
		} else {
			sheen.setColorAt(0.0, QColor(0xff, 0xff, 0xff, 66));
			sheen.setColorAt(0.50, QColor(0xec, 0xe5, 0xf9, 0));
			sheen.setColorAt(1.0, QColor(0x7c, 0x4d, 0xdb, 28));
		}
		p.setPen(Qt::NoPen);
		p.setBrush(sheen);
		p.drawPath(fillPath);
	}

	const auto edgePath = VariableRoundedRectPath(
		rect.adjusted(0.5, 0.5, -0.5, -0.5),
		std::max(0, radiusTopLeft - 1),
		std::max(0, radiusTopRight - 1),
		std::max(0, radiusBottomLeft - 1),
		std::max(0, radiusBottomRight - 1));
	const auto borderColor = outbg
		? (dark ? QColor(0xc4, 0xa3, 0xff, 58) : QColor(0x7c, 0x4d, 0xdb, 52))
		: (dark ? QColor(0xeb, 0xe2, 0xff, 34) : QColor(0x93, 0x33, 0xea, 42));
	p.setBrush(Qt::NoBrush);
	p.setPen(QPen(borderColor, 1.));
	p.drawPath(edgePath);

	p.restore();
}

} // namespace AyuUi::KuromiFx
