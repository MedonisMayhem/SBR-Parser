#ifndef BUDGETPROCESSOR_H
#define BUDGETPROCESSOR_H

#include <QString>
#include <QVector>
#include <QMap>

// 1. Перечисление типов приложений
enum class AppType {
    Vedomstvennaya = 0,
    Raspredelenie = 1
};

// 2. Исходная строка из Сводной росписи (ОБЪЯВЛЕНА НАВЕРХУ)
struct BudgetRow {
    QString kbk;
    QString vedomstvo;
    QString razdel;
    QString csr;
    QString kvr;
    QString name;
    double amount2026 = 0.0; // Сумма 2026
    double amount2027 = 0.0; // Сумма 2027
    double amount2028 = 0.0; // Сумма 2028
};

struct OutputBudgetRecord {
    QString svodnyReestr;
    QString razdel;
    QString podrazdel;
    QString csr;
    QString kvr;
    double sum2026 = 0.0;    // Результат 2026 (в тыс. руб)
    double sum2027 = 0.0;    // Результат 2027 (в тыс. руб)
    double sum2028 = 0.0;    // Результат 2028 (в тыс. руб)
};

// 4. Класс-обработчик
class BudgetProcessor {
public:
    // Объявление статической карты для кодов ведомств
    static QMap<QString, QString> departmentMap;

    // СТРОГО ПРОВЕРЬТЕ НАЛИЧИЕ ЭТОЙ СТРОКИ: Она связывает mainwindow с реализацией!
    static bool loadMappingFromJson(const QString& jsonPath);

    // Метод агрегации данных росписи
    static QVector<OutputBudgetRecord> processBudgetData(const QVector<BudgetRow>& rawRows, AppType type);

    // Функция получения 8-значного кода Сводного реестра ГИС
    static QString getSvodnyReestrCode(const QString& vedomstvo) {
        if (departmentMap.contains(vedomstvo)) {
            return departmentMap.value(vedomstvo);
        }
        return vedomstvo; // Если кода нет в JSON, отдаем сам 3-значный код
    }
};

#endif // BUDGETPROCESSOR_H
