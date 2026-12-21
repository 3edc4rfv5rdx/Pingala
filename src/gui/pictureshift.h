#pragma once

#include <QObject>
#include <QPoint>
#include <QTimer>
#include <QVariantAnimation>

namespace pingala {

// Keeps a still picture from burning into the screen: once a minute the
// picture glides a little aside, in a random direction.
class PictureShift : public QObject
{
    Q_OBJECT

public:
    // The picture never goes farther than this from its place, in screen
    // pixels along each axis.
    static constexpr int MAX_SHIFT = 12;

    explicit PictureShift(QObject *parent = nullptr);

    void start();
    // Puts the picture back to its place and leaves it there.
    void stop();

    // A random place, noticeably away from 'current'.
    static QPoint nextShift(const QPoint &current);

signals:
    // How far from its place the picture is to be now.
    void shifted(const QPoint &shift);

private:
    QTimer m_timer;
    QVariantAnimation m_glide;
};

} // namespace pingala
