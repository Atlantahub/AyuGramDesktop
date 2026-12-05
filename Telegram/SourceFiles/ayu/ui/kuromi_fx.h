// Kuromi UI & motion effects inspired by KuroGravity.
#pragma once

#include "crl/crl_time.h"

#include <QtCore/QRect>
#include <QtGui/QPainter>
#include <QtGui/QPainterPath>

namespace AyuUi::KuromiFx {

[[nodiscard]] bool IsEnabled();
[[nodiscard]] bool IsDark();

[[nodiscard]] QPainterPath DialogRowCardPath(QRect geometry, bool narrow);

void PaintDialogRowCard(
	QPainter &p,
	QRect geometry,
	bool active,
	bool selected,
	bool unread,
	bool narrow);

void PaintTranslateBarBackground(
	QPainter &p,
	QRect rect,
	bool active);

void PaintTopBarAccent(
	QPainter &p,
	QRect rect);

void PaintComposerGlow(
	QPainter &p,
	QRect full,
	bool roundedMode,
	int radius,
	bool focused,
	crl::time elapsedMs);

void PaintMessageBubbleOverlay(
	QPainter &p,
	QRect geometry,
	int radiusTopLeft,
	int radiusTopRight,
	int radiusBottomLeft,
	int radiusBottomRight,
	bool outbg,
	bool isPattern,
	bool isPartialSlice);

} // namespace AyuUi::KuromiFx
