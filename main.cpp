
#include <QApplication>
#include <QWidget>
#include <QLineEdit>
#include <QPushButton>
#include <QLabel>
#include <QGridLayout>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QTimer>
#include <QIntValidator>
#include <QFutureWatcher>
#include <QtConcurrent/QtConcurrentRun>
#include <QFont>

#include <array>
#include <vector>
#include <thread>
#include <utility>
#include <algorithm>

using Board = std::array<std::array<int, 9>, 9>;
using Position = std::pair<int, int>;

struct ValidationResult {
    bool valid = false;
    std::vector<Position> badCells;
};

// فحص مجموعة واحدة: صف أو عمود أو مربع 3x3
void checkUnit(
    const Board& board,
    const std::vector<Position>& positions,
    bool& unitValid,
    std::vector<Position>& markedCells)
{
    std::array<int, 10> counts{};

    for (const auto& position : positions) {
        int row = position.first;
        int col = position.second;
        int value = board[row][col];

        if (value < 1 || value > 9) {
            unitValid = false;
            markedCells.push_back(position);
        } else {
            counts[value]++;
        }
    }

    for (const auto& position : positions) {
        int row = position.first;
        int col = position.second;
        int value = board[row][col];

        if (value >= 1 && value <= 9 && counts[value] > 1) {
            unitValid = false;
            markedCells.push_back(position);
        }
    }

    for (int number = 1; number <= 9; number++) {
        if (counts[number] != 1) {
            unitValid = false;
        }
    }
}

// التحقق باستخدام 28 std::thread
ValidationResult validateSudoku(const Board& board)
{
    ValidationResult result;

    // 27 خيطاً لفحص الصفوف والأعمدة والمربعات
    std::array<bool, 27> unitValid;
    unitValid.fill(true);

    std::array<std::vector<Position>, 27> markedCells;

    // الخيط رقم 28: المنسق الذي ينشئ خيوط الفحص وينتظرها
    std::thread coordinatorThread([&]() {

        std::vector<std::thread> workers;
        workers.reserve(27);

        // 9 Threads لفحص الصفوف
        for (int row = 0; row < 9; row++) {

            std::vector<Position> positions;

            for (int col = 0; col < 9; col++) {
                positions.push_back({row, col});
            }

            int index = row;

            workers.emplace_back([&, index, positions]() {
                checkUnit(
                    board,
                    positions,
                    unitValid[index],
                    markedCells[index]
                );
            });
        }

        // 9 Threads لفحص الأعمدة
        for (int col = 0; col < 9; col++) {

            std::vector<Position> positions;

            for (int row = 0; row < 9; row++) {
                positions.push_back({row, col});
            }

            int index = 9 + col;

            workers.emplace_back([&, index, positions]() {
                checkUnit(
                    board,
                    positions,
                    unitValid[index],
                    markedCells[index]
                );
            });
        }

        // 9 Threads لفحص مربعات 3x3
        for (int box = 0; box < 9; box++) {

            std::vector<Position> positions;

            int startRow = (box / 3) * 3;
            int startCol = (box % 3) * 3;

            for (int row = startRow; row < startRow + 3; row++) {
                for (int col = startCol; col < startCol + 3; col++) {
                    positions.push_back({row, col});
                }
            }

            int index = 18 + box;

            workers.emplace_back([&, index, positions]() {
                checkUnit(
                    board,
                    positions,
                    unitValid[index],
                    markedCells[index]
                );
            });
        }

        // انتظار انتهاء جميع خيوط الفحص
        for (auto& worker : workers) {
            worker.join();
        }
    });

    // انتظار انتهاء الخيط المنسق أيضاً
    coordinatorThread.join();

    result.valid = std::all_of(
        unitValid.begin(),
        unitValid.end(),
        [](bool value) {
            return value;
        }
    );

    // جمع الخانات التي اكتُشفت فيها أخطاء
    std::array<std::array<bool, 9>, 9> bad{};

    for (const auto& group : markedCells) {
        for (const auto& position : group) {
            bad[position.first][position.second] = true;
        }
    }

    for (int row = 0; row < 9; row++) {
        for (int col = 0; col < 9; col++) {
            if (bad[row][col]) {
                result.badCells.push_back({row, col});
            }
        }
    }

    return result;
}

class SudokuWindow : public QWidget
{
private:

    std::array<std::array<QLineEdit*, 9>, 9> cells{};

    QPushButton* validateButton;
    QPushButton* clearButton;
    QPushButton* resetTimerButton;

    QLabel* statusLabel;
    QLabel* timerLabel;

    QTimer* timer;
    int elapsedSeconds = 0;

    QFutureWatcher<ValidationResult> watcher;

    QString cellStyle(int row, int col, bool bad = false)
    {
        QString style =
            "QLineEdit {"
            "background-color: white;"
            "color: #172554;"
            "font-size: 20px;"
            "font-weight: bold;"
            "border: 1px solid #94a3b8;";

        if (col % 3 == 0)
            style += "border-left: 3px solid #1e293b;";

        if (row % 3 == 0)
            style += "border-top: 3px solid #1e293b;";

        if (col == 8)
            style += "border-right: 3px solid #1e293b;";

        if (row == 8)
            style += "border-bottom: 3px solid #1e293b;";

        if (bad) {
            style +=
                "background-color: #fecaca;"
                "color: #b91c1c;";
        }

        style += "}";

        return style;
    }

    void resetCellColors()
    {
        for (int row = 0; row < 9; row++) {
            for (int col = 0; col < 9; col++) {
                cells[row][col]->setStyleSheet(
                    cellStyle(row, col)
                );
            }
        }
    }

    void updateTimer()
    {
        elapsedSeconds++;

        int minutes = elapsedSeconds / 60;
        int seconds = elapsedSeconds % 60;

        timerLabel->setText(
            QString("Time: %1:%2")
                .arg(minutes, 2, 10, QChar('0'))
                .arg(seconds, 2, 10, QChar('0'))
        );
    }

    void clearBoard()
    {
        if (watcher.isRunning())
            return;

        for (int row = 0; row < 9; row++) {
            for (int col = 0; col < 9; col++) {
                cells[row][col]->clear();
            }
        }

        resetCellColors();

        statusLabel->setText("Enter Sudoku numbers and press VALIDATE.");
        statusLabel->setStyleSheet(
            "color: #334155; font-size: 15px; font-weight: bold;"
        );

        timer->start();
    }

    void resetTimer()
    {
        elapsedSeconds = 0;

        timerLabel->setText("Time: 00:00");

        timer->start();
    }

    void validateBoard()
    {
        if (watcher.isRunning())
            return;

        resetCellColors();

        Board board{};

        // قراءة الأرقام من الواجهة
        for (int row = 0; row < 9; row++) {
            for (int col = 0; col < 9; col++) {

                QString value = cells[row][col]->text().trimmed();

                if (value.isEmpty()) {
                    statusLabel->setText(
                        "Incomplete Sudoku! Fill all cells."
                    );

                    statusLabel->setStyleSheet(
                        "color: #d97706; font-size: 15px; font-weight: bold;"
                    );

                    return;
                }

                bool ok = false;
                int number = value.toInt(&ok);

                if (!ok || number < 1 || number > 9) {
                    statusLabel->setText(
                        "Invalid input! Enter numbers from 1 to 9."
                    );
                    return;
                }

                board[row][col] = number;
            }
        }

        validateButton->setEnabled(false);

        statusLabel->setText("Checking Sudoku...");
        statusLabel->setStyleSheet(
            "color: #2563eb; font-size: 15px; font-weight: bold;"
        );

        // تشغيل عملية الفحص في الخلفية حتى لا تتجمد الواجهة
        watcher.setFuture(
            QtConcurrent::run([board]() {
                return validateSudoku(board);
            })
        );
    }

    void showResult()
    {
        ValidationResult result = watcher.result();

        validateButton->setEnabled(true);

        if (result.valid) {

            statusLabel->setText("Valid Sudoku! All checks passed.");

            statusLabel->setStyleSheet(
                "color: #15803d; font-size: 15px; font-weight: bold;"
            );

            timer->stop();
        }
        else {

            for (const auto& position : result.badCells) {
                int row = position.first;
                int col = position.second;

                cells[row][col]->setStyleSheet(
                    cellStyle(row, col, true)
                );
            }

            statusLabel->setText(
                "Invalid Sudoku! Duplicate numbers found."
            );

            statusLabel->setStyleSheet(
                "color: #dc2626; font-size: 15px; font-weight: bold;"
            );
        }
    }

public:

    SudokuWindow()
    {
        setWindowTitle("Sudoku Solution Validator");
        setMinimumSize(570, 700);

        setStyleSheet(
            "QWidget { background-color: #f1f5f9; }"
        );

        QVBoxLayout* mainLayout = new QVBoxLayout(this);

        QLabel* title = new QLabel("SUDOKU SOLUTION VALIDATOR");

        title->setAlignment(Qt::AlignCenter);
        title->setStyleSheet(
            "font-size: 25px;"
            "font-weight: bold;"
            "color: #1e3a8a;"
            "padding: 12px;"
        );

        mainLayout->addWidget(title);

        QLabel* subtitle = new QLabel(
            "Enter numbers from 1 to 9 in every cell"
        );

        subtitle->setAlignment(Qt::AlignCenter);
        subtitle->setStyleSheet(
            "font-size: 14px; color: #475569; padding-bottom: 8px;"
        );

        mainLayout->addWidget(subtitle);

        // إنشاء شبكة Sudoku 9x9
        QGridLayout* gridLayout = new QGridLayout();

        gridLayout->setSpacing(2);
        gridLayout->setContentsMargins(12, 12, 12, 12);

        for (int row = 0; row < 9; row++) {
            for (int col = 0; col < 9; col++) {

                QLineEdit* edit = new QLineEdit();

                edit->setAlignment(Qt::AlignCenter);
                edit->setMaxLength(1);
                edit->setFixedSize(48, 48);

                edit->setValidator(
                    new QIntValidator(1, 9, edit)
                );

                edit->setStyleSheet(
                    cellStyle(row, col)
                );

                cells[row][col] = edit;

                gridLayout->addWidget(edit, row, col);
            }
        }

        mainLayout->addLayout(gridLayout);

        // الأزرار
        QHBoxLayout* buttonLayout = new QHBoxLayout();

        validateButton = new QPushButton("VALIDATE");
        clearButton = new QPushButton("CLEAR");
        resetTimerButton = new QPushButton("RESET TIMER");

        QString buttonStyle =
            "QPushButton {"
            "background-color: #2563eb;"
            "color: white;"
            "font-size: 14px;"
            "font-weight: bold;"
            "padding: 12px;"
            "border-radius: 7px;"
            "}"
            "QPushButton:hover {"
            "background-color: #1d4ed8;"
            "}"
            "QPushButton:disabled {"
            "background-color: #94a3b8;"
            "}";

        validateButton->setStyleSheet(buttonStyle);

        clearButton->setStyleSheet(
            buttonStyle.replace("#2563eb", "#475569")
                       .replace("#1d4ed8", "#334155")
        );

        resetTimerButton->setStyleSheet(
            "QPushButton {"
            "background-color: #0f766e;"
            "color: white;"
            "font-size: 14px;"
            "font-weight: bold;"
            "padding: 12px;"
            "border-radius: 7px;"
            "}"
            "QPushButton:hover {"
            "background-color: #115e59;"
            "}"
        );

        buttonLayout->addWidget(validateButton);
        buttonLayout->addWidget(clearButton);
        buttonLayout->addWidget(resetTimerButton);

        mainLayout->addLayout(buttonLayout);

        // رسالة النتيجة
        statusLabel = new QLabel(
            "Enter Sudoku numbers and press VALIDATE."
        );

        statusLabel->setAlignment(Qt::AlignCenter);
        statusLabel->setWordWrap(true);

        statusLabel->setStyleSheet(
            "color: #334155;"
            "font-size: 15px;"
            "font-weight: bold;"
            "padding: 10px;"
        );

        mainLayout->addWidget(statusLabel);

        // المؤقت
        timerLabel = new QLabel("Time: 00:00");

        timerLabel->setAlignment(Qt::AlignCenter);

        timerLabel->setStyleSheet(
            "font-size: 20px;"
            "font-weight: bold;"
            "color: #1e3a8a;"
            "padding: 8px;"
        );

        mainLayout->addWidget(timerLabel);

        timer = new QTimer(this);

        connect(
            timer,
            &QTimer::timeout,
            this,
            [this]() {
                updateTimer();
            }
        );

        connect(
            validateButton,
            &QPushButton::clicked,
            this,
            [this]() {
                validateBoard();
            }
        );

        connect(
            clearButton,
            &QPushButton::clicked,
            this,
            [this]() {
                clearBoard();
            }
        );

        connect(
            resetTimerButton,
            &QPushButton::clicked,
            this,
            [this]() {
                resetTimer();
            }
        );

        connect(
            &watcher,
            &QFutureWatcher<ValidationResult>::finished,
            this,
            [this]() {
                showResult();
            }
        );

        timer->start();
    }
};

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);

    SudokuWindow window;

    window.show();

    return app.exec();
}
