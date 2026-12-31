// A real magnifying glass: half a ball of crown glass that lies some way above the page. A ray that comes straight down meets the
// curved side at the angle a with sin a = r/R, goes on at b with sin b = sin a / n (Snell), leaves the flat side at c with
// sin c = n·sin(a - b), and lands nearer to the middle than it started. Lengths in parts of the lens's radius.
#pragma once
#include <QImage>
#include <QPainter>
#include <functional>
#include <vector>

class Lens {
  public:
    static constexpr double INDEX = 1.5168;                    // BK7 at 588 nm, as in the glass of the desktop
    // power: how much larger things are in the middle, 1.1 and more. From it follows how high the lens is held.
    explicit Lens(double power = 2);
    double power() const { return m_power; }
    double height() const { return m_height; }                 // of the flat side over the page
    double lands(double r) const;                              // where on the page one looks who looks in at r, 0..1

    // The round picture in the lens: `sharp` is the page around its middle, `reach` of the lens's radius wide in each direction.
    QImage look(const QImage& sharp, double reach, int size) const;
    double reach() const { return m_reach; }                   // how far from the middle anything is seen at all

  private:
    double              trace(double r) const;
    double              m_power, m_height, m_reach = 1;
    std::vector<double> m_table;
};
