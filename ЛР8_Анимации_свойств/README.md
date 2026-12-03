# ЛР8. Анимированный индикатор загрузки (QPropertyAnimation)

## Задание

Освоить анимацию свойств в Qt: `QPropertyAnimation`, `QAbstractAnimation`,
`QEasingCurve`, группы `QParallelAnimationGroup`/`QSequentialAnimationGroup`
и `QPauseAnimation`. Сделать кастомный спиннер с собственным свойством
`angle`, плавное появление/исчезновение дочернего виджета и диалога, а также
доказать, что анимации не блокируют GUI-поток.

## Что делали и в каком порядке

1. Разобрали, как `QPropertyAnimation` ищет свойство по имени через
   метаобъект и почему без `Q_PROPERTY` + `Q_OBJECT` анимация молча не
   работает.
2. Сделали `SpinnerWidget`: свойство `angle` (0…360), бесконечная анимация с
   `Linear`, 12 точек с затуханием в `paintEvent()`.
3. Добавили кастомное свойство `spinColor` и анимацию `QColor` — показали,
   что механизм один и тот же для геометрии, цвета и прозрачности.
4. Сделали появление/исчезновение спиннера через `QGraphicsOpacityEffect`,
   потому что `windowOpacity` у дочерних виджетов не работает.
5. Собрали сцену с демо-боксом (вне layout, иначе анимация `geometry`
   подавляется) и панель управления: кривые, группы, диалог, уведомление.
6. Реализовали `NotificationWidget` (slide → pause → fade) и `FadeDialog`
   (`windowOpacity` у окна верхнего уровня).
7. Прогнали сценарий с реальными кадрами идущих анимаций.

## Что изучили

- `QAbstractAnimation` — машина состояний `Stopped/Paused/Running` с
  `duration()`, `loopCount()` (-1 = бесконечно), `start()/stop()` и
  сигналом `finished()`.
- `QPropertyAnimation(target, "имя")` интерполирует значение и на каждом тике
  вызывает сеттер. Свойство должно быть `Q_PROPERTY` с `READ` и `WRITE`;
  `NOTIFY` для анимации не обязателен.
- Сеттер обязан вызывать `update()`, иначе значение меняется, а картинка —
  нет. Рисование по-прежнему живёт в `paintEvent()` (связка с ЛР6).
- `QEasingCurve` меняет только форму интерполяции, но не длительность:
  `Linear` — равномерно, `InOutQuad` — разгон/торможение, `OutBounce` —
  отскок, `OutElastic` — пружина.
- Группы — сами `QAbstractAnimation`: `QParallelAnimationGroup` запускает
  детей одновременно, `QSequentialAnimationGroup` — по очереди,
  `QPauseAnimation` — пауза в последовательности.
- `windowOpacity` работает только у окон верхнего уровня; для дочернего
  виджета нужен `QGraphicsOpacityEffect` и анимация его свойства `opacity`.
- Анимации не блокируют GUI: единый таймер (`QUnifiedTimer`) тикает в цикле
  событий и между тиками поток свободен. Антипример —
  `for(...) { setAngle(a); QThread::msleep(16); }` — замораживает интерфейс.
- `DeleteWhenStopped` решает владение одноразовыми анимациями; группы владеют
  добавленными в них анимациями.

## Устройство проекта

```
MainWindow
├── QFrame *stage            сцена фиксированной высоты
│   ├── QWidget *demoBox     вне layout: geometry — объект анимаций
│   └── SpinnerWidget        центр пересчитывается в resizeEvent()
├── QComboBox easingCombo    Linear / InOutQuad / OutBounce / OutElastic
├── QLineEdit probeEdit      доказательство отзывчивости GUI
└── NotificationWidget       slide → pause → fade (оверлей)
```

### `проект/spinner.h` и `spinner.cpp`

Ключевой класс работы.

- `Q_OBJECT` **и** `Q_PROPERTY(int angle READ angle WRITE setAngle)`,
  `Q_PROPERTY(QColor spinColor ...)`. Без макроса MOC не зарегистрирует
  свойства, и `QPropertyAnimation` в рантайме напишет «trying to animate a
  non-existing property» — это рантайм-симптом, а не ошибка сборки.
- `setAngle()`/`setSpinColor()` меняют поле и вызывают `update()`. Без
  `update()` спиннер «вращался бы в невидимом состоянии».
- Конструктор создаёт `QGraphicsOpacityEffect` с `opacity 0.0` — старт
  невидимым, появление через `fadeIn()`.
- `m_spinAnim` — 0→360, `duration 1200`, `loopCount -1`, `Linear`:
  равномерное бесконечное вращение.
- `fadeIn()/fadeOut()` создают одноразовую анимацию `opacity` с
  `DeleteWhenStopped` — ручного `delete` нет.
- `paintEvent()`: `translate(center)` + `rotate(m_angle)`, 12 точек с
  `alpha = 40 + 215*i/11`, `save()/restore()` вокруг каждой точки, чтобы
  мутации painter не «протекали». Лога в `paintEvent` нет намеренно: он
  вызывается каждый кадр.

### `проект/overlays.h` и `overlays.cpp`

- `NotificationWidget` — дочерний оверлей. `showAnimated()` ставит его за
  правой границей родителя, затем пересобирает `QSequentialAnimationGroup`:
  `slide` (`geometry`, `OutCubic`), `pause` (`QPauseAnimation`), `fade`
  (`opacity` эффекта, `InQuad`). По `finished()` группа скрывает виджет.
  `m_group->clear()` перед пересборкой обязателен: группа владеет детьми и
  удаляет их. У класса **нет** `Q_OBJECT`: он не вводит сигналов и свойств,
  только методы и лямбды-приёмники.
- `FadeDialog` — окно верхнего уровня. `showAnimated()` ставит
  `windowOpacity(0)` до `show()` и анимирует до 1.0; `fadeOutAndClose()`
  гасит до 0, скрывает и возвращает `1.0` для следующего показа.
  `Q_OBJECT` тоже не нужен.

### `проект/mainwindow.h` и `mainwindow.cpp`

- `m_demoBox` создаётся **мимо layout** и позиционируется `setGeometry()`.
  Layout перезаписывал бы `geometry` на каждом пересчёте и подавил бы
  анимацию положения/размера — это главная ловушка темы.
- `resizeEvent()` перецентрирует спиннер, но не трогает демо-бокс.
- `animateSpinColor()` анимирует кастомное свойство `spinColor` — `QColor`
  интерполируется через `QVariant`.
- `animateGeometry()` анимирует стандартное `geometry` с кривой из
  комбобокса; флаг `m_geomAlt` переключает «туда/обратно».
- `runGroupDemo()` собирает
  `sequential(parallel(pos+size), pause 500, parallel(обратно))`; на
  `finished()` пишет `[GROUP] последовательность завершена`.
- Одноразовые анимации создаются в куче с родителем и/или
  `DeleteWhenStopped`: стековый объект умер бы по выходе из слота.

### `проект/main.cpp` и `CMakeLists.txt`

`app.exec()` обязателен: единый таймер анимаций живёт в цикле событий, без
него не тикнет ни одна `QPropertyAnimation`. CMake включает `AUTOMOC`
(из-за `Q_PROPERTY`), `Qt6::Widgets`, C++17, `-Wall -Wextra`.

## Ключевые решения и почему именно так

| Решение | Причина |
|---|---|
| `Q_PROPERTY` + `Q_OBJECT` у спиннера | без них `QPropertyAnimation` не найдёт свойство |
| `setAngle()` вызывает `update()` | значение без перерисовки не видно |
| `QGraphicsOpacityEffect` для спиннера | `windowOpacity` у дочернего виджета не действует |
| `windowOpacity` только у `FadeDialog` | это окно верхнего уровня |
| Демо-бокс вне layout | layout перезаписывает `geometry` |
| `m_group->clear()` перед пересборкой | группа владеет дочерними анимациями |
| `DeleteWhenStopped` у одноразовых анимаций | не нужно вручную удалять |
| Нет логов в `paintEvent`/сеттерах | вызов каждый кадр, лог затопил бы консоль |
| Поле-проба в интерфейсе | наглядно доказывает отзывчивость GUI |

## Как проверяли

Сценарий `lab8_shots` поднял окно, кликал кнопки и снимал кадры в середине
анимаций. Итог — **29 проверок, 0 ошибок**:

- старт: спиннер не вращается, `opacity 0`;
- после старта: `spinning() == true`, `opacity → 1`, ввод в поле-пробу
  проходит во время вращения;
- анимация `spinColor` доводит цвет до `#e74c3c`;
- `geometry` с `OutBounce` реально движется между стартом и целью;
- группа отрабатывает все три фазы и присылает `[GROUP] последовательность
  завершена`;
- уведомление доезжает до правого верхнего угла, затем скрывается по
  `finished()` группы;
- диалог показывается с `windowOpacity → 1`, кнопка запускает fade out.

Фрагмент `скриншоты/scenario.log`:

```
[SPIN] start (angle 0->360, Linear, loop=-1)
[FADE] fade in 300 мс
[COLOR] анимация spinColor -> #e74c3c
[GEOM] geometry -> (576,120,140x140), easing=OutBounce
[GROUP] sequential(parallel(pos+size), pause 500, parallel(обратно))
[GROUP] последовательность завершена
[NOTIFY] показ: slide 400 мс, hold 1500 мс, fade 350 мс
[NOTIFY] группа завершена, уведомление скрыто
[DIALOG] fade in (windowOpacity 0->1)
[DIALOG] fade out завершён, диалог скрыт
```

## Сборка и запуск

```bash
cd проект
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
./build/AnimationDemo
```

Локальное окружение:

```bash
source /home/master/учёба/.toolchain/env.sh
```

Для проверки без окна: `QT_QPA_PLATFORM=offscreen ./build/AnimationDemo`.

## Как проверить вручную

1. «Спиннер: старт/стоп» — спиннер плавно проявляется и равномерно
   вращается; повторное нажатие останавливает и гасит.
2. Во время вращения печатать в поле-пробу — текст появляется сразу,
   интерфейс не замерзает.
3. «Цвет спиннера» — плавный переход синий↔красный.
4. «Геометрия бокса» при разных кривых: `Linear` — ровно, `InOutQuad` —
   разгон/торможение, `OutBounce` — отскок, `OutElastic` — пружина.
5. «Группа (par+seq+pause)» — бокс одновременно едет и меняет размер,
   замирает на 500 мс, затем едет обратно и растёт.
6. «Уведомление (slide)» — плашка выезжает из-за правого края, держится,
   гаснет и скрывается.
7. «Диалог (fade)» — окно проявляется; кнопка внутри плавно гасит его.
8. Для контраста (мысленно или закомментированным кодом) заменить вращение
   на `for (a=0..360) { setAngle(a); QThread::msleep(16); }` — интерфейс
   замрёт до конца цикла.

## Скриншоты

Семь PNG и `scenario.log` — в [`скриншоты/`](скриншоты/). Что на каждом
кадре — в [`скриншоты/README.md`](скриншоты/README.md).

## Вывод

Анимация в Qt — это изменение данных свойства маленькими порциями из цикла
событий. Каркас сам находит свойство в метаобъекте и вызывает сеттер; от
программиста нужны `Q_PROPERTY`, `Q_OBJECT` и `update()` в сеттере. Группы и
кривые позволяют описывать сложные сценарии декларативно, а `windowOpacity`
против `QGraphicsOpacityEffect` — хороший пример того, что «свойство есть» и
«свойство работает для этого объекта» не одно и то же.
