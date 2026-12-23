// A local record of crashes. When Inkling crashes, a short text file is
// written to <data folder>/crashes: the version, the system, what went wrong
// (signal or exception) and the functions that were running. Never the text
// of a note, and nothing is sent anywhere: the person can open the folder and
// attach a report to an issue if they want to.
#pragma once

#include <QString>
#include <QStringList>

namespace crashlog {

// Call once, early. Keeps the ten newest reports.
void install(const QString &folder);
QString folder();
// Reports from a crash the person has not been told about yet.
QStringList fresh();
// Marks them as told.
void acknowledge();

} // namespace crashlog
