/*
 * Визуализация сортировок — Qt 5.15
 * Односвязный список
 * Вариант: Сортировка прямыми вставками (Insertion Sort)
 */

#include <QApplication>
#include <QWidget>
#include <QTimer>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QPushButton>
#include <QLabel>
#include <QComboBox>
#include <QSpinBox>
#include <QSlider>
#include <QPainter>
#include <QPaintEvent>
#include <cstdlib>
#include <ctime>

// ============================================================
struct Node {
    int   value;
    Node* next;
};

// Фазы визуализации одного шага
enum VisPhase {
    PhaseMove,      // индекс(ы) только что переместились
    PhaseBlink,     // мигаем сравниваемые элементы
    PhaseAction     // выполняем сравнение / обмен
};

// ============================================================
struct State {
    Node* head;
    int   size;
    int   maxValue;

    int   algo;                 // 0 - Bubble, 1 - Insertion (Прямая вставка)

    int   genMin;
    int   genMax;
    int   arrayType;

    // Индексы алгоритма
    int   pass;
    Node* iNode;                // внешний индекс  -> ЗЕЛЁНЫЙ
    Node* jNode;                // внутренний индекс -> ЖЁЛТЫЙ
    Node* minNode;
    int   key;
    bool  innerStarted;

    // Подсветка сравнения
    Node* comparing1;
    Node* comparing2;

    // Управление фазами
    VisPhase phase;
    int      blinkLeft;         // сколько тиков мигания осталось

    int   comparisons;
    int   swaps;

    bool  running;
    bool  finished;
    int   speedMs;
};

// Состояние объявляем глобальным
State g;

// ============================================================
//                     Функции для односвязного списка
// ============================================================

Node* createNode(int value)
{
    Node* n = (Node*)malloc(sizeof(Node));
    if (n != NULL) {
        n->value = value;
        n->next  = NULL;
    }
    return n;
}

/*
 * Ответ на вопрос: почему в clearList передаётся двойной указатель (Node** head)?
 * В языке Си аргументы передаются в функцию по значению (копируются).
 * Если передать одинарный указатель (Node* head), то присваивание head = NULL
 * изменит только локальную копию внутри функции, а внешний указатель g.head
 * продолжит хранить адрес удалённой памяти («висячий указатель»).
 * Двойной указатель (Node** head) позволяет изменить сам оригинал указателя g.head
 * и безопасно обнулить его (*head = NULL) после освобождения всех узлов.
 */
void clearList(Node** head)
{
    if (head == NULL) return;

    Node* current = *head;
    Node* nextNode = NULL;

    while (current != NULL) {
        nextNode = current->next;
        free(current);
        current = nextNode;
    }

    *head = NULL;
}

// Создание односвязного списка из массива
void buildListFromArray(Node** head, int *mas, int size)
{
    clearList(head);
    if (mas == NULL || size <= 0) return;

    Node* tail = NULL;
    for (int i = 0; i < size; i++) {
        Node* newNode = createNode(mas[i]);
        if (newNode == NULL) return;

        if (*head == NULL) {
            *head = newNode;
            tail = newNode;
        } else {
            tail->next = newNode;
            tail = newNode;
        }
    }
}

int findMax(Node* head)
{
    if (!head) return 1;
    int m = head->value;
    for (Node* p = head->next; p; p = p->next) {
        if (p->value > m) m = p->value;
    }
    return m;
}

// Вспомогательная функция: найти узел, стоящий ПЕРЕД заданным узлом target
// (нужна для движения влево в односвязном списке)
Node* getPrevNode(Node* head, Node* target)
{
    if (head == NULL || head == target) return NULL;
    Node* p = head;
    while (p != NULL && p->next != target) {
        p = p->next;
    }
    return p;
}

// Простой обмен значений двух узлов
void swapValues(Node* a, Node* b)
{
    if (a == NULL || b == NULL) return;
    int temp = a->value;
    a->value = b->value;
    b->value = temp;
}

// ============================================================
//                     Генерация данных
// ============================================================

int* createArray(int size, int minVal, int maxVal, int type)
{
    if (size <= 0) return NULL;
    if (minVal > maxVal) {
        int tmp = minVal;
        minVal = maxVal;
        maxVal = tmp;
    }

    int* arr = (int*)malloc(size * sizeof(int));
    if (arr == NULL) return NULL;

    int range = maxVal - minVal + 1;

    if (type == 0) {
        // 0: Случайный массив
        for (int i = 0; i < size; i++) {
            arr[i] = minVal + rand() % range;
        }
    } else if (type == 1) {
        // 1: Обратный порядок (от большего к меньшему)
        for (int i = 0; i < size; i++) {
            arr[i] = maxVal - (i * (maxVal - minVal)) / (size > 1 ? size - 1 : 1);
        }
    } else if (type == 2) {
        // 2: Почти отсортированный
        for (int i = 0; i < size; i++) {
            arr[i] = minVal + (i * (maxVal - minVal)) / (size > 1 ? size - 1 : 1);
        }
        for (int k = 0; k < size / 4; k++) {
            int idx1 = rand() % size;
            int idx2 = rand() % size;
            int tmp = arr[idx1];
            arr[idx1] = arr[idx2];
            arr[idx2] = tmp;
        }
    } else {
        // 3: Мало уникальных значений
        int levels = 4;
        for (int i = 0; i < size; i++) {
            int step = rand() % levels;
            arr[i] = minVal + (step * (maxVal - minVal)) / (levels - 1);
        }
    }

    return arr;
}

void generateNewData()
{
    const int SIZE = 16;
    int* arr = createArray(SIZE, g.genMin, g.genMax, g.arrayType);

    if (arr != NULL) {
        buildListFromArray(&(g.head), arr, SIZE);
        free(arr);
    }

    g.size     = SIZE;
    g.maxValue = findMax(g.head);
    if (g.maxValue < 1) g.maxValue = 1;
}

// ============================================================
void resetAlgorithmState()
{
    g.pass         = 0;
    g.iNode        = g.head;
    g.jNode        = NULL;
    g.minNode      = NULL;
    g.key          = 0;
    g.innerStarted = false;

    g.comparing1   = NULL;
    g.comparing2   = NULL;

    g.phase        = PhaseMove;
    g.blinkLeft    = 0;

    g.comparisons  = 0;
    g.swaps        = 0;

    g.running      = false;
    g.finished     = false;
}

// ============================================================
//          ПОШАГОВЫЕ АЛГОРИТМЫ С ФАЗАМИ ВИЗУАЛИЗАЦИИ
// ============================================================

void startBlink(Node* a, Node* b)
{
    g.comparing1 = a;
    g.comparing2 = b;
    g.blinkLeft  = 5;
    g.phase      = PhaseBlink;
}

// -------------------- 0: Bubble Sort (Пузырёк) --------------------
bool stepBubble()
{
    if (!g.head || g.size < 2) return true;

    if (g.phase == PhaseMove) {
        if (!g.innerStarted) {
            g.jNode = g.head;
            g.innerStarted = true;
            return false;
        }

        if (g.jNode && g.jNode->next) {
            startBlink(g.jNode, g.jNode->next);
            return false;
        }

        g.pass++;
        g.innerStarted = false;
        g.jNode = NULL;
        g.comparing1 = g.comparing2 = NULL;

        if (g.pass >= g.size - 1)
            return true;

        g.phase = PhaseMove;
        return false;
    }

    if (g.phase == PhaseAction) {
        g.comparing1 = g.jNode;
        g.comparing2 = g.jNode->next;
        g.comparisons++;

        if (g.jNode->value > g.jNode->next->value) {
            swapValues(g.jNode, g.jNode->next);
            g.swaps++;
        }

        g.jNode = g.jNode->next;
        g.comparing1 = g.comparing2 = NULL;
        g.phase = PhaseMove;
        return false;
    }

    return false;
}

// -------------------- 1: Insertion Sort (Прямая вставка) --------------------
bool stepInsertion()
{
    if (!g.head || g.size < 2) return true;

    if (g.phase == PhaseMove) {
        if (!g.innerStarted) {
            g.iNode = g.head->next;
            if (g.iNode == NULL) return true;

            g.jNode = g.iNode;
            g.innerStarted = true;
            return false;
        }

        Node* prev = getPrevNode(g.head, g.jNode);

        if (prev != NULL) {
            startBlink(prev, g.jNode);
            return false;
        } else {
            g.iNode = g.iNode->next;
            if (g.iNode == NULL) {
                g.jNode = NULL;
                g.comparing1 = g.comparing2 = NULL;
                return true;
            }
            g.jNode = g.iNode;
            return false;
        }
    }

    if (g.phase == PhaseAction) {
        Node* prev = getPrevNode(g.head, g.jNode);

        if (prev != NULL) {
            g.comparisons++;

            if (prev->value > g.jNode->value) {
                swapValues(prev, g.jNode);
                g.swaps++;
                g.jNode = prev;
            } else {
                g.iNode = g.iNode->next;
                if (g.iNode == NULL) {
                    g.jNode = NULL;
                    g.comparing1 = g.comparing2 = NULL;
                    return true;
                }
                g.jNode = g.iNode;
            }
        }

        g.comparing1 = NULL;
        g.comparing2 = NULL;
        g.phase = PhaseMove;
        return false;
    }

    return false;
}
// ============================================================
//                   Отрисовка столбиков
// ============================================================

void drawBars(QPainter &p, int w, int h)
{
    p.fillRect(0, 0, w, h, QColor(24, 24, 30));

    if (!g.head || g.size == 0) return;

    int gap = 3;
    int barW = (w - 24) / g.size - gap;
    if (barW < 6) barW = 6;

    int maxH = h - 52;
    int x = 12;

    bool blinkOn = (g.blinkLeft % 2 == 1);

    for (Node* node = g.head; node; node = node->next) {
        int barH = (node->value * maxH) / g.maxValue;
        if (barH < 4) barH = 4;
        int y = h - barH - 32;

        QColor color(55, 140, 210);

        if (node == g.jNode)
            color = QColor(240, 190, 40);

        if (node == g.iNode)
            color = QColor(45, 185, 85);

        if (node == g.comparing1 || node == g.comparing2) {
            if (g.phase == PhaseBlink && g.blinkLeft > 0)
                color = blinkOn ? QColor(255, 65, 65) : QColor(90, 30, 30);
            else
                color = QColor(230, 60, 60);
        }

        p.setBrush(color);
        p.setPen(Qt::NoPen);
        p.drawRoundedRect(x, y, barW, barH, 4, 4);

        p.setPen(QColor(220, 220, 220));
        p.setFont(QFont("Segoe UI", 9));
        p.drawText(x - 1, h - 24, barW + 2, 18,
                   Qt::AlignHCenter | Qt::AlignTop,
                   QString::number(node->value));

        x += barW + gap;
    }

    p.setPen(QColor(160, 160, 160));
    p.setFont(QFont("Segoe UI", 10));
    p.drawText(12, 18, "Зелёный = i (внешний)    Жёлтый = j (внутренний)    Красный + мигание = сравнение");
}

// ============================================================
//                    Виджеты Qt (Интерфейс)
// ============================================================

class Canvas : public QWidget
{
    Q_OBJECT
public:
    explicit Canvas(QWidget *parent = nullptr) : QWidget(parent) {
        setMinimumHeight(330);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    }
protected:
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing, true);
        drawBars(p, width(), height());
    }
};

class MainWindow : public QWidget
{
    Q_OBJECT
public:
    MainWindow(QWidget *parent = nullptr) : QWidget(parent)
    {
        setWindowTitle("Визуализация сортировок — односвязный список (Qt 5.15)");
        resize(960, 660);

        comboAlgo = new QComboBox;
        comboAlgo->addItem("Bubble Sort (Пузырёк)");
        comboAlgo->addItem("Insertion Sort (Прямая вставка)");

        comboType = new QComboBox;
        comboType->addItem("Случайный");
        comboType->addItem("Обратный порядок");
        comboType->addItem("Почти отсортированный");
        comboType->addItem("Мало уникальных");

        spinMin = new QSpinBox;
        spinMin->setRange(1, 999);
        spinMin->setValue(5);
        spinMin->setPrefix("от ");

        spinMax = new QSpinBox;
        spinMax->setRange(1, 999);
        spinMax->setValue(99);
        spinMax->setPrefix("до ");

        btnGenerate = new QPushButton("Сгенерировать");

        sliderSpeed = new QSlider(Qt::Horizontal);
        sliderSpeed->setRange(50, 800);
        sliderSpeed->setValue(220);
        sliderSpeed->setMinimumWidth(150);
        lblSpeed = new QLabel("220 мс");

        btnStart = new QPushButton("Старт");
        btnPause = new QPushButton("Пауза");
        btnReset = new QPushButton("Сброс");

        statsLabel = new QLabel;
        statsLabel->setStyleSheet("font-size: 14px; color: #e0e0e0; padding: 4px;");

        canvas = new Canvas;

        QHBoxLayout *row1 = new QHBoxLayout;
        row1->addWidget(new QLabel("Алгоритм:"));
        row1->addWidget(comboAlgo);
        row1->addSpacing(12);
        row1->addWidget(new QLabel("Тип:"));
        row1->addWidget(comboType);
        row1->addSpacing(8);
        row1->addWidget(spinMin);
        row1->addWidget(spinMax);
        row1->addWidget(btnGenerate);
        row1->addStretch();

        QHBoxLayout *row2 = new QHBoxLayout;
        row2->addWidget(new QLabel("Скорость:"));
        row2->addWidget(sliderSpeed);
        row2->addWidget(lblSpeed);
        row2->addSpacing(20);
        row2->addWidget(btnStart);
        row2->addWidget(btnPause);
        row2->addWidget(btnReset);
        row2->addStretch();

        QVBoxLayout *mainLay = new QVBoxLayout(this);
        mainLay->addLayout(row1);
        mainLay->addLayout(row2);
        mainLay->addWidget(statsLabel);
        mainLay->addWidget(canvas, 1);

        timer = new QTimer(this);

        connect(timer, &QTimer::timeout, this, &MainWindow::onTimer);

        connect(btnStart,    &QPushButton::clicked, this, &MainWindow::onStart);
        connect(btnPause,    &QPushButton::clicked, this, &MainWindow::onPause);
        connect(btnReset,    &QPushButton::clicked, this, &MainWindow::onReset);
        connect(btnGenerate, &QPushButton::clicked, this, &MainWindow::onGenerate);
        connect(comboAlgo,   QOverload<int>::of(&QComboBox::currentIndexChanged),
                this, &MainWindow::onAlgoChanged);
        connect(sliderSpeed, &QSlider::valueChanged, this, &MainWindow::onSpeedChanged);

        g.head = NULL;
        g.genMin = 5;
        g.genMax = 99;
        g.arrayType = 0;
        g.speedMs = 220;
        g.algo = 0;

        generateNewData();
        resetAlgorithmState();
        updateStats();
        canvas->update();
    }

    ~MainWindow() { clearList(&(g.head)); }

private slots:
    void onTimer()
    {
        if (!g.running || g.finished) return;

        if (g.phase == PhaseBlink) {
            if (g.blinkLeft > 0) {
                g.blinkLeft--;
                canvas->update();
                return;
            }
            g.phase = PhaseAction;
        }

        bool done = false;

        switch (g.algo) {
        case 0: done = stepBubble();    break;
        case 1: done = stepInsertion(); break;
        }

        updateStats();
        canvas->update();

        if (done) {
            g.finished = true;
            g.running  = false;
            timer->stop();
            btnStart->setText("Старт");
            statsLabel->setText(statsLabel->text() + "   Готово");
        }
    }

    void onStart()
    {
        if (g.finished) {
            resetAlgorithmState();
            canvas->update();
        }
        g.running  = true;
        g.finished = false;
        timer->start(g.speedMs);
        btnStart->setText("Идёт...");
    }

    void onPause()
    {
        if (!g.running) return;
        g.running = false;
        timer->stop();
        btnStart->setText("Старт");
    }

    void onReset()
    {
        timer->stop();
        generateNewData();
        resetAlgorithmState();
        updateStats();
        canvas->update();
        btnStart->setText("Старт");
    }

    void onGenerate()
    {
        timer->stop();
        g.genMin    = spinMin->value();
        g.genMax    = spinMax->value();
        g.arrayType = comboType->currentIndex();
        generateNewData();
        resetAlgorithmState();
        updateStats();
        canvas->update();
        btnStart->setText("Старт");
    }

    void onAlgoChanged(int index)
    {
        g.algo = index;
        onReset();
    }

    void onSpeedChanged(int value)
    {
        g.speedMs = value;
        lblSpeed->setText(QString("%1 мс").arg(value));
        if (g.running)
            timer->setInterval(value);
    }

private:
    void updateStats()
    {
        const char* names[] = {"Bubble Sort", "Insertion Sort"};

        statsLabel->setText(
            QString("[%1]   Сравнений: %2    Обменов: %3    Элементов: %4")
                .arg(names[g.algo])
                .arg(g.comparisons)
                .arg(g.swaps)
                .arg(g.size));
    }

    QComboBox   *comboAlgo;
    QComboBox   *comboType;
    QSpinBox    *spinMin;
    QSpinBox    *spinMax;
    QPushButton *btnGenerate;
    QSlider     *sliderSpeed;
    QLabel      *lblSpeed;
    QPushButton *btnStart;
    QPushButton *btnPause;
    QPushButton *btnReset;
    QLabel      *statsLabel;
    Canvas      *canvas;
    QTimer      *timer;
};

int main(int argc, char *argv[])
{
    srand((unsigned int)time(NULL));

    QApplication app(argc, argv);
    app.setStyle("Fusion");

    MainWindow w;
    w.show();

    return app.exec();
}

#include "main.moc"
