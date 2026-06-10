#include "mainwindow.h"
#include "./ui_mainwindow.h"
#include "budgetprocessor.h"
#include "xlsxdocument.h"
#include <QFileDialog>
#include <QMessageBox>
#include <QDir>
#include <QFile>
#include <QTextStream>
#include <QDebug> // Обязательно добавьте этот инклюд в самый верх файла!


MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
{

    ui->setupUi(this);

    this->setWindowTitle("Формирование отчёт для ЭБ по 5.17");
    this->resize(598,165);
    this->setFixedSize(598, 165);



    ui->lineEdit->setReadOnly(true);
    ui->lineEdit_2->setReadOnly(true);

    ui->comboBox->clear();
    ui->comboBox->addItem("Приложение №6: Ведомственная структура", static_cast<int>(AppType::Vedomstvennaya));
    ui->comboBox->addItem("Приложение №7: Распределение БА", static_cast<int>(AppType::Raspredelenie));

    connect(ui->pushButton,&QPushButton::clicked, this,&MainWindow::onBrowseInputFile);
    connect(ui->pushButton_2,&QPushButton::clicked, this,&MainWindow::onBrowseOutputDir);
    connect(ui->pushButton_3, &QPushButton::clicked, this, &MainWindow::onConvert);
    connect(ui->comboBox, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &MainWindow::resetProgressBar);

    ui->progressBar->setRange(0, 100);
    ui->progressBar->setValue(0);
    ui->progressBar->setTextVisible(true);
    ui->progressBar->setAlignment(Qt::AlignCenter);

}

MainWindow::~MainWindow()
{
    delete ui;
}

void MainWindow::onBrowseInputFile()
{
    resetProgressBar();

    QString filePath = QFileDialog::getOpenFileName(
                this,
                "Выберите Сводную бюджетную роспись",
                QDir::homePath(),
                "Документы Excel (*.xlsx *.xls)"
    );

    if(!filePath.isEmpty())
    {
        ui->lineEdit->setText(filePath);
    }
}


void MainWindow::onBrowseOutputDir()
{
    resetProgressBar();

    QString dirPath = QFileDialog::getExistingDirectory(
                this,
                "Выберите папку для сохранения",
                QDir::homePath(),
                QFileDialog::ShowDirsOnly | QFileDialog::DontResolveSymlinks
    );

    if(!dirPath.isEmpty())
    {
        ui->lineEdit_2->setText(dirPath);
    }
}

void MainWindow::onConvert()
{
    QString inputExcel = ui->lineEdit->text().trimmed();
    QString outputDir = ui->lineEdit_2->text().trimmed();

    if(inputExcel.isEmpty() || outputDir.isEmpty()) {
        QMessageBox::warning(this, "Внимание", "Пожалуйста, выберите исходный файл и папку сохранения!");
        return;
    }

    QString jsonPath = qApp->applicationDirPath() + "/departments.json";
    if (!BudgetProcessor::loadMappingFromJson(jsonPath)) {
        // Если файла нет, выводим предупреждение, но не падает — сработает резервный вывод кодов
        QMessageBox::warning(this, "Внимание",
            "Файл справочника ведомств 'departments.json' не найден или поврежден!\n"
            "Коды ведомств будут выведены без изменений.");
    }

    AppType selectedType = static_cast<AppType>(ui->comboBox->currentData().toInt());

    ui->comboBox->setEnabled(false);
    ui->pushButton->setEnabled(false);
    ui->pushButton_2->setEnabled(false);
    ui->pushButton_3->setEnabled(false);

    ui->progressBar->setValue(0);
    ui->progressBar->setFormat("Загрузка файла...");
    qApp->processEvents();

    QXlsx::Document srcXlsx(inputExcel);
    if (!srcXlsx.load()) {
        QMessageBox::critical(this, "Ошибка", "Не удалось загрузить выбранный Excel файл!");
        ui->comboBox->setEnabled(true);
        ui->pushButton->setEnabled(true);
        ui->pushButton_2->setEnabled(true);
        ui->pushButton_3->setEnabled(true);
        return;
    }

    int lastRow = srcXlsx.dimension().lastRow();
    int lastCol = srcXlsx.dimension().lastColumn();

    // Индексы базовых классификационных колонок
    int colVed = 2;
    int colRaz = 3;
    int colCsr = 4;
    int colKvr = 5;

    // Номера колонок для динамического считывания сумм
    int colYear1 = -1;
    int colYear2 = -1;
    int colYear3 = -1;

    // Переменные для автоматического вычленения года
    QString txtYear1 = "Очередной год";
    QString txtYear2 = "1-й плановый";
    QString txtYear3 = "2-й плановый";

    // Регулярное выражение для поиска любого 4-значного числа (года) в строке
    QRegularExpression yearRegex("(\\d{4})");

    // 1. АВТОПОИСК СТОЛБЦОВ И ВЫЧЛЕНЕНИЕ ГОДА (Строка 5)
    int colKosgu = -1;
    for (int c = 1; c <= lastCol; ++c) {
        QString txt = srcXlsx.read(5, c).toString().trimmed();

        if (txt.contains("Вед."))  colVed = c;
        if (txt.contains("Разд.")) colRaz = c;
        if (txt.contains("Ц.ст.")) colCsr = c;
        if (txt.contains("Расх.")) colKvr = c;
        if (txt.contains("КОСГУ") || txt.contains("РегКласс")) {
            colKosgu = c;
        }
    }

    // Сканируем столбцы после КОСГУ для поиска реальных числовых данных
    if (colKosgu != -1) {
        for (int c = colKosgu + 1; c <= lastCol; ++c) {
            QString txt = srcXlsx.read(5, c).toString().trimmed();

            // Пропускаем технические пустые столбцы
            if (txt.isEmpty() || txt == "-" || txt == "\\" || txt == ".") continue;

            // Ищем год (4 цифры) в тексте заголовка
            QRegularExpressionMatch match = yearRegex.match(txt);
            QString extractedYear = match.hasMatch() ? match.captured(1) + " год" : txt;

            // Фиксируем первый найденный значащий год
            if (colYear1 == -1) {
                colYear1 = c;
                txtYear1 = extractedYear;
                continue;
            }
            // Фиксируем второй год (убрано ошибочное ограничение на идущие подряд колонки)
            if (colYear2 == -1 && c > colYear1) {
                colYear2 = c;
                txtYear2 = extractedYear;
                continue;
            }
            // Фиксируем третий год (теперь колонка 23 успешно зачитается сразу после 22)
            if (colYear3 == -1 && c > colYear2) {
                colYear3 = c;
                txtYear3 = extractedYear;
                break; // Все три года успешно определены — выходим из цикла поиска
            }
        }
    }
    QVector<BudgetRow> rawData;

    // СТРОГО С 6-й СТРОКИ: Пропускаем первые 4 строки (объединенная надпись) и 5-ю строку (заголовки)
    for (int row = 6; row <= lastRow; ++row) {

        int progress = static_cast<int>((static_cast<double>(row) / lastRow) * 100);
        ui->progressBar->setValue(progress);
        ui->progressBar->setFormat(QString("Обработка строк: %1%").arg(progress));

        // Каждые 50 строк принудительно обновляем интерфейс, чтобы он не "замерзал"
        if (row % 50 == 0) {
            qApp->processEvents();
        }

        // Чтение кодов КБК из левой части таблицы
        QString vedomstvo = srcXlsx.read(row, 2).toString().trimmed(); // Колонка 2 (B): Вед.
        QString razdel    = srcXlsx.read(row, 3).toString().trimmed(); // Колонка 3 (C): Разд.
        QString csr       = srcXlsx.read(row, 4).toString().trimmed(); // Колонка 4 (D): Ц.ст.
        QString kvr       = srcXlsx.read(row, 5).toString().trimmed(); // Колонка 5 (E): Расх. (КВР)

        // ЧТЕНИЕ СУММ ПО ТОЧНЫМ ГЕОМЕТРИЧЕСКИМ КОЛОНКАМ:
        // С учетом 4 пустых колонок (-) и 6 технических колонок (\)
        double s26 = srcXlsx.read(row, 13).toDouble(); // Колонка 13 (M): Сумма на текущий год
        double s27 = srcXlsx.read(row, 20).toDouble(); // Колонка 20 (T): Сумма на текущий год + 1
        double s28 = srcXlsx.read(row, 21).toDouble(); // Колонка 21 (U): Сумма на текущий год + 2

        // ФИЛЬТР МУСОРА И ПРОМЕЖУТОЧНЫХ ИТОГОВ
        // Пропускаем строки без ведомства, строки общих итогов ведомства ("000") и пустые строки КВР
        if (vedomstvo.isEmpty() || kvr == "000" || kvr.isEmpty() || razdel == "0000") {
            continue;
        }

        // Пропускаем нулевые строки, чтобы не перегружать реестр загрузки
        if (s26 == 0.0 && s27 == 0.0 && s28 == 0.0) {
            continue;
        }

        BudgetRow item;
        item.vedomstvo  = vedomstvo;
        item.razdel     = razdel;
        item.csr        = csr;
        item.kvr        = kvr;
        item.amount2026 = s26;
        item.amount2027 = s27;
        item.amount2028 = s28;

        rawData.append(item);
    }

    if (rawData.isEmpty()) {
        QMessageBox::warning(this, "Внимание", "Не удалось извлечь детальные КБК с суммами.\nУбедитесь, что открыт верный файл росписи.");
        ui->progressBar->setValue(0);
        ui->progressBar->setFormat("Ошибка");
        ui->comboBox->setEnabled(true);
        ui->pushButton->setEnabled(true);
        ui->pushButton_2->setEnabled(true);
        ui->pushButton_3->setEnabled(true);
        return;
    }

    ui->progressBar->setValue(95);
    ui->progressBar->setFormat("Сохранение итогового файла...");
    qApp->processEvents();

    QVector<OutputBudgetRecord> processedData = BudgetProcessor::processBudgetData(rawData, selectedType);

    // СБОРКА ИТОГОВОГО ТЕХНОЛОГИЧЕСКОГО РЕЕСТРА ДЛЯ ГИС
    QString finalXlsx = outputDir + (selectedType == AppType::Vedomstvennaya ?
                        "/Загрузка_Смарт_Приложение_6.xlsx" : "/Загрузка_Смарт_Приложение_7.xlsx");

    QXlsx::Document outXlsx;
    QXlsx::Format numFormat;
    numFormat.setNumberFormat("0.0");

    if (selectedType == AppType::Vedomstvennaya) {
        outXlsx.write("A1", "№ п/п");
        outXlsx.write("B1", "Код главного распорядителя средств бюджета по Сводному реестру");
        outXlsx.write("C1", "Код раздела");
        outXlsx.write("D1", "Код подраздела");
        outXlsx.write("E1", "Код целевой статьи расходов бюджета");
        outXlsx.write("F1", "Код вида расходов");
        outXlsx.write("G1", txtYear1);
        outXlsx.write("H1", txtYear2);
        outXlsx.write("I1", txtYear3);

        int r = 2;
        for (const auto& rec : processedData) {
            outXlsx.write(r, 1, r - 1);
            outXlsx.write(r, 2, rec.svodnyReestr);
            outXlsx.write(r, 3, rec.razdel);
            outXlsx.write(r, 4, rec.podrazdel);
            outXlsx.write(r, 5, rec.csr);
            outXlsx.write(r, 6, rec.kvr);
            outXlsx.write(r, 7, rec.sum2026, numFormat);
            outXlsx.write(r, 8, rec.sum2027, numFormat);
            outXlsx.write(r, 9, rec.sum2028, numFormat);
            r++;
        }
    }
    else {
        outXlsx.write("A1", "№ п/п");
        outXlsx.write("B1", "Код раздела");
        outXlsx.write("C1", "Код подраздела");
        outXlsx.write("D1", "Код целевой статьи расходов бюджета");
        outXlsx.write("E1", "Код вида расходов");
        outXlsx.write("F1", txtYear1);
        outXlsx.write("G1", txtYear2);
        outXlsx.write("H1", txtYear3);

        int r = 2;
        for (const auto& rec : processedData) {
            outXlsx.write(r, 1, r - 1);
            outXlsx.write(r, 2, rec.razdel);
            outXlsx.write(r, 3, rec.podrazdel);
            outXlsx.write(r, 4, rec.csr);
            outXlsx.write(r, 5, rec.kvr);
            outXlsx.write(r, 6, rec.sum2026, numFormat);
            outXlsx.write(r, 7, rec.sum2027, numFormat);
            outXlsx.write(r, 8, rec.sum2028, numFormat);
            r++;
        }
    }


    bool saveSuccess = outXlsx.saveAs(finalXlsx);
    if (saveSuccess) {
        ui->progressBar->setValue(100);
        ui->progressBar->setFormat("Готово! Файл успешно сохранен.");
    } else {
        ui->progressBar->setValue(0);
        ui->progressBar->setFormat("Ошибка сохранения!");
        QMessageBox::critical(this, "Ошибка",
            "Не удалось сохранить итоговый файл!\n"
            "Возможно, целевой файл уже открыт в Microsoft Excel или у программы нет прав на запись в эту папку.");

        // Разблокируем интерфейс перед выходом из-за ошибки
        ui->comboBox->setEnabled(true);
        ui->pushButton->setEnabled(true);
        ui->pushButton_2->setEnabled(true);
        ui->pushButton_3->setEnabled(true);
        return;
    }

    qApp->processEvents();

    // 3. РАЗБЛОКИРУЕМ ИНТЕРФЕЙС ОБРАТНО
    ui->comboBox->setEnabled(true);
    ui->pushButton->setEnabled(true);
    ui->pushButton_2->setEnabled(true);
    ui->pushButton_3->setEnabled(true);

    // 4. Показываем финальное окно уведомления
    QString successMsg = (selectedType == AppType::Vedomstvennaya) ?
                         "Реестр Приложения №6 успешно сформирован!" :
                         "Реестр Приложения №7 успешно сформирован!";
    QMessageBox::information(this, "Успех", successMsg);
}

void MainWindow::resetProgressBar()
{
    ui->progressBar->setValue(0);
    ui->progressBar->setFormat("Ожидание запуска...");
    qApp->processEvents(); // Мгновенно обновляем интерфейс
}



