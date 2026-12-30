#pragma once

#include <QString>
#include <QJsonObject>

namespace AgentWorkspace {
// Executes a bounded set of workspace actions. Call from a worker thread.
QString execute(const QJsonObject &manifest, const QString &workspaceRoot);
QString describe(const QJsonObject &manifest);
}
