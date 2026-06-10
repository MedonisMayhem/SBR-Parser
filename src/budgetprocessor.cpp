#include "budgetprocessor.h"
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>

// Инициализируем статическую карту в cpp файле
QMap<QString, QString> BudgetProcessor::departmentMap;

bool BudgetProcessor::loadMappingFromJson(const QString& jsonPath) {
    departmentMap.clear();

    QFile file(jsonPath);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        return false; // Не удалось открыть файл (например, его нет по указанному пути)
    }

    // Читаем весь файл в память
    QByteArray jsonData = file.readAll();
    file.close();

    // Парсим JSON
    QJsonDocument doc = QJsonDocument::fromJson(jsonData);
    if (doc.isNull() || !doc.isObject()) {
        return false; // Файл поврежден или структура JSON некорректна
    }

    QJsonObject jsonObj = doc.object();

    // Переносим все ключи и значения из JSON в нашу рабочую карту QMap
    for (auto it = jsonObj.begin(); it != jsonObj.end(); ++it) {
        departmentMap.insert(it.key(), it.value().toString());
    }

    return true;
}


struct SmartKey {
    QString vedomstvo;
    QString razdel;
    QString podrazdel;
    QString csr;
    QString kvr;

    bool operator<(const SmartKey& other) const {
        return std::tie(vedomstvo, razdel, podrazdel, csr, kvr) <
               std::tie(other.vedomstvo, other.razdel, other.podrazdel, other.csr, other.kvr);
    }
};

struct YearlyAmount {
    double s26 = 0.0;
    double s27 = 0.0;
    double s28 = 0.0;
};

QVector<OutputBudgetRecord> BudgetProcessor::processBudgetData(const QVector<BudgetRow>& rawRows, AppType type) {
    QVector<OutputBudgetRecord> result;
    QMap<SmartKey, YearlyAmount> aggregationMap;

    for (const auto& row : rawRows) {
        SmartKey key;
        key.vedomstvo = BudgetProcessor::getSvodnyReestrCode(row.vedomstvo);

        if (row.razdel.length() >= 4) {
            key.razdel = row.razdel.left(2);
            key.podrazdel = row.razdel.right(2);
        } else {
            key.razdel = row.razdel;
            key.podrazdel = "00";
        }

        key.csr = row.csr;
        key.kvr = row.kvr;

        // Агрегируем три года раздельно
        aggregationMap[key].s26 += row.amount2026;
        aggregationMap[key].s27 += row.amount2027;
        aggregationMap[key].s28 += row.amount2028;
    }

    for (auto it = aggregationMap.begin(); it != aggregationMap.end(); ++it) {
        OutputBudgetRecord record;
        record.svodnyReestr = it.key().vedomstvo;
        record.razdel       = it.key().razdel;
        record.podrazdel    = it.key().podrazdel;
        record.csr          = it.key().csr;
        record.kvr          = it.key().kvr;

        // Перевод в тыс. рублей
        record.sum2026 = it.value().s26 / 1000.0;
        record.sum2027 = it.value().s27 / 1000.0;
        record.sum2028 = it.value().s28 / 1000.0;

        result.append(record);
    }

    return result;
}
