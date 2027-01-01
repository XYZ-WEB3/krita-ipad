// Draws the controls of the touch interface into pictures for a visual check.
#include "KisIOSTouchColorWheel.h"
#include "KisTouchDialogStyle.h"
#include "KisTouchNewPictureDialog.h"
#include <QMessageBox>
#include <QPushButton>
#include <QStyleFactory>
#include "KisIOSTouchCommandList.h"
#include "KisIOSTouchControls.h"
#include <QApplication>
#include <QLabel>
#include <QMenu>
#include <QPainter>
#include <QVBoxLayout>
using namespace KisIOSTouch;
class Paper : public QWidget {
    void paintEvent(QPaintEvent *) override { QPainter p(this); p.fillRect(rect(), QColor(90, 92, 98)); p.fillRect(rect().adjusted(150, 90, -150, -40), Qt::white); }
};
static IconButton *b(Capsule *c, Glyph g, bool on = false) { auto *x = new IconButton(g, "x", c); x->setCheckable(true); x->setChecked(on); c->addWidget(x); return x; }
int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    Paper w; w.resize(1180, 820);
    auto *doc = new Capsule(Qt::Horizontal, &w);
    b(doc, Glyph::Back)->setLabel("Галерея"); b(doc, Glyph::None)->setLabel("Портрет"); b(doc, Glyph::More); b(doc, Glyph::Hide);
    doc->move(10, 10); doc->resize(doc->sizeHint());
    auto *tools = new Capsule(Qt::Horizontal, &w);
    for (Glyph g : {Glyph::Select, Glyph::Transform, Glyph::Fill, Glyph::Shapes, Glyph::Assistants, Glyph::Text, Glyph::Sampler, Glyph::Expand}) b(tools, g);
    tools->resize(tools->sizeHint()); tools->move(430, 10);
    auto *draw = new Capsule(Qt::Horizontal, &w);
    b(draw, Glyph::Brush, true); b(draw, Glyph::Smudge); b(draw, Glyph::Eraser); draw->addSeparator(); b(draw, Glyph::Layers); b(draw, Glyph::None)->setWell(QColor(214, 84, 60));
    draw->resize(draw->sizeHint()); draw->move(1170 - draw->width(), 10);
    auto *side = new Capsule(Qt::Vertical, &w); side->layout()->setSpacing(6);
    auto *s1 = new TrackSlider(Qt::Vertical, "a", side); s1->setGlyph(Glyph::Size); s1->setPosition(.45); s1->setCaption("Размер"); s1->setValueText("1000"); side->addWidget(s1, 1);
    auto *s2 = new TrackSlider(Qt::Vertical, "b", side); s2->setGlyph(Glyph::Opacity); s2->setPosition(1); s2->setCaption("Непрозр."); s2->setValueText("100%"); side->addWidget(s2, 1);
    b(side, Glyph::Undo); b(side, Glyph::Redo)->setEnabled(false);
    side->setGeometry(10, 170, side->sizeHint().width(), 540);
    auto *bub = new ValueBubble(&w); bub->setBrush(64, .8, "64 пикс."); bub->resize(bub->sizeHint()); bub->move(75, 200);
    auto *p = new Panel("Кисти", "pin", "close", &w); p->setPinned(true); p->setGeometry(834, 70, 336, 720);
    auto *l = p->contentLayout();
    l->addWidget(new SegmentedControl({"Библиотека", "Настройки"}, p));
    auto *chips = new ChipBar(p); chips->setChips({"Избранное", "Цифровые", "Эскиз", "Текстуры"}); chips->setCurrentIndex(0); l->addWidget(chips);
    const char *names[] = {"Размер кисти", "Непрозрачность кисти", "Поток кисти", "Сглаживание линий"}; qreal v[] = {.5, .8, 1, .2}; const char *t[] = {"24 px", "80%", "100%", "12"};
    for (int i = 0; i < 4; ++i) { auto *s = new TrackSlider(Qt::Horizontal, names[i], p); s->setPosition(v[i]); s->setValueText(t[i]); l->addWidget(s); }
    l->addWidget(createCaption("Нажим пера меняет", p));
    auto *g = new SwitchGroup(p); g->addSwitch("Размер")->setChecked(true); g->addSwitch("Непрозрачность"); l->addWidget(g);
    l->addWidget(createCaption("Чувствительность к нажиму для всех кистей", p)); l->addWidget(new SegmentedControl({"Мягкая", "Обычная", "Жёсткая"}, p));
    auto *h = new QHBoxLayout; auto *r = new WideButton("Сбросить", p); r->setEnabled(false); h->addWidget(r); h->addWidget(new WideButton("Сохранить", p)); l->addLayout(h); l->addStretch();
    QMenu m1("Файл"), m2("Вид"); m1.addAction("Сохранить"); auto *e = m1.addMenu("Экспорт"); e->addAction("PNG"); m1.addAction("Печать")->setEnabled(false); auto *c = m2.addAction("Сетка"); c->setCheckable(true); c->setChecked(true);
    auto *cp = new Panel("Все команды", "pin", "close", &w); cp->setGeometry(240, 70, 300, 300);
    auto *cl = new KisIOSTouchCommandList("Поиск команд", "Ничего не найдено", cp); cp->contentLayout()->addWidget(cl); cl->setMenus({m1.menuAction(), m2.menuAction()});
    auto *q = new Panel("Цвет", "pin", "close", &w); q->setGeometry(240, 385, 300, 425);
    auto *wh = new ColorWheel("c", q); wh->setColor({.05, .7, .85}); q->contentLayout()->addWidget(wh, 1);
    auto *sg = new SwatchGrid("s", q); sg->setColors({Qt::red, Qt::green, Qt::blue, Qt::yellow, Qt::black, Qt::white, Qt::cyan, QColor(200, 120, 80)}); q->contentLayout()->addWidget(sg);
    auto *rm = new RadialMenu("c", &w); rm->move(548, 250); rm->wheel()->setColor({.6, .6, .8});
    QImage pic(64, 64, QImage::Format_RGB32); pic.fill(Qt::white); { QPainter x(&pic); x.setPen(QPen(Qt::darkGray, 6)); x.drawLine(10, 54, 54, 10); }
    rm->setItems({{"a", pic}, {"b", pic, Glyph::None, true}, {"c", pic}, {"d", pic}, {"e", pic}, {"u", {}, Glyph::Undo}, {"e", {}, Glyph::Eraser, true}, {"p", {}, Glyph::Sampler}});
    auto *gl = new Capsule(Qt::Horizontal, &w); for (Glyph x : {Glyph::Forward, Glyph::Add, Glyph::Visible, Glyph::Hidden, Glyph::Duplicate, Glyph::MergeDown, Glyph::MoveUp, Glyph::MoveDown, Glyph::Delete}) b(gl, x); gl->resize(gl->sizeHint()); gl->move(560, 760);
    auto *row = new Capsule(Qt::Horizontal, &w);
    const char *captions[] = {"Копия", "Слить", "Выше", "Ниже", "Ещё", "Удалить"}; int n = 0;
    for (Glyph x : {Glyph::Duplicate, Glyph::MergeDown, Glyph::MoveUp, Glyph::MoveDown, Glyph::More, Glyph::Delete}) { b(row, x)->setCaption(captions[n], n == 5 ? QColor(255, 105, 97) : Qt::white); ++n; }
    row->resize(row->sizeHint()); row->move(548, 690);
    w.show(); app.processEvents();
    const QString file = argc > 1 ? argv[1] : "gallery.png";
    const bool saved = w.grab().save(file);
    app.setStyle(new KisTouchDialogStyle(QStyleFactory::create("fusion")));
    QPalette dark; dark.setColor(QPalette::Window, QColor(44, 44, 46)); dark.setColor(QPalette::WindowText, Qt::white); dark.setColor(QPalette::Text, Qt::white); app.setPalette(dark);
    QMessageBox box(QMessageBox::Warning, "Сохранить изменения?", "В рисунке «Портрет» есть несохранённые изменения. Если их не сохранить, они пропадут.", QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel);
    box.button(QMessageBox::Save)->setText("Сохранить"); box.button(QMessageBox::Discard)->setText("Не сохранять"); box.button(QMessageBox::Cancel)->setText("Отмена");
    box.setDefaultButton(QMessageBox::Save); box.show(); app.processEvents();
    QLocale::setDefault(QLocale(QLocale::Russian, QLocale::Russia));
    KisTouchNewPictureDialog first({QSize(2360, 1640), 264, false}, QSize(2360, 1640), 1024LL * 1024 * 1024, &w); first.show(); app.processEvents(); first.grab().save(file + ".new.png");
    QWidget narrow; narrow.resize(590, 820); narrow.show();
    KisTouchNewPictureDialog huge({QSize(11811, 11811), 300, true}, QSize(2360, 1640), 1024LL * 1024 * 1024, &narrow); huge.show(); app.processEvents(); huge.grab().save(file + ".new-narrow.png");
    QWidget third; third.resize(393, 820); third.show();
    KisTouchNewPictureDialog slim({QSize(2480, 3508), 300, false}, QSize(2360, 1640), 1024LL * 1024 * 1024, &third); slim.show(); app.processEvents(); slim.grab().save(file + ".new-slim.png");
    return saved && box.grab().save(file + ".dialog.png") ? 0 : 1;
}
