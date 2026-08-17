#pragma once

#include <QString>

namespace RuntimeLog {

void initialize();
void write(const QString &message);
void setStage(const QString &stage);
QString filePath();

}  // namespace RuntimeLog
