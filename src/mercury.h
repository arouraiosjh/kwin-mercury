/*
    SPDX-FileCopyrightText: 2026 Giannis
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include <effect/effectwindow.h>
#include <effect/offscreeneffect.h>
#include <effect/timeline.h>

#include <QHash>
#include <QPointF>

#include <chrono>
#include <memory>

class GLShader;

namespace KWin
{

#if defined(MERCURY_KWIN_6_7_API)
class RenderView;
#endif

struct MercuryAnimation
{
    EffectWindowVisibleRef visibleRef;
    TimeLine timeLine;
    QPointF seed;
    QPointF center;
};

class MercuryEffect : public OffscreenEffect
{
    Q_OBJECT

public:
    MercuryEffect();
    ~MercuryEffect() override;

    static bool supported();

    void reconfigure(ReconfigureFlags flags) override;
#if defined(MERCURY_KWIN_6_7_API)
    void prePaintScreen(ScreenPrePaintData &data) override;
    void prePaintWindow(RenderView *view, EffectWindow *window, WindowPrePaintData &data) override;
#else
    void prePaintScreen(ScreenPrePaintData &data, std::chrono::milliseconds presentTime) override;
    void prePaintWindow(EffectWindow *window, WindowPrePaintData &data, std::chrono::milliseconds presentTime) override;
#endif
    void postPaintScreen() override;
    bool isActive() const override;

    int requestedEffectChainPosition() const override
    {
        return 50;
    }

protected:
    void apply(EffectWindow *w, int mask, WindowPaintData &data, WindowQuadList &quads) override;

private Q_SLOTS:
    void slotWindowAdded(EffectWindow *w);
    void slotWindowDeleted(EffectWindow *w);
    void slotMinimizedChanged(EffectWindow *w);

private:
    bool isAnimatedWindow(EffectWindow *w) const;
    void startAnimation(EffectWindow *w);
    QPointF targetPoint(EffectWindow *w) const;
    void initShader();

    QHash<EffectWindow *, MercuryAnimation> m_animations;
    std::unique_ptr<GLShader> m_shader;

    std::chrono::milliseconds m_duration{520};
    qreal m_stretch = 1.0;
    qreal m_shine = 0.9;
    qreal m_size = 0.55;
};

} // namespace KWin
