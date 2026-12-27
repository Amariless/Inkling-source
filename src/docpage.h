// The page shown for one tab: an optional notification banner above the
// editor. The editor is created the first time the tab is shown.
#pragma once

#include <QPointer>
#include <QWidget>
#include <functional>

class Document;
class Editor;
class QLabel;
class QHBoxLayout;
class QVBoxLayout;

class DocPage : public QWidget
{
    Q_OBJECT
public:
    DocPage(Document *doc, QWidget *parent);
    ~DocPage() override;

    Document *doc() const { return m_doc; }
    Editor *editor() const { return m_editor; }
    Editor *ensureEditor();
    void saveViewState();

    using Action = QPair<QString, std::function<void()>>;
    void showBanner(const QString &text, const QList<Action> &actions);
    void hideBanner();
    // The file does not look like text: open it anyway?
    void askAboutBinary();
    bool bannerVisible() const;

Q_SIGNALS:
    void editorCreated(Editor *e);
    void closeRequested();
    void languageChanged();

private:
    void createEditor();
    void restoreViewState();
    void startBackgroundLoad();
    void showWaiting(const QString &text, const QList<Action> &actions);
    void followFilling();

    QWidget *m_waiting = nullptr;   // "Opening…" or the very-large-file question
    bool m_hugeAccepted = false;
    bool m_backgroundTried = false;
    bool m_fillBanner = false;

    QPointer<Document> m_doc;
    Editor *m_editor = nullptr;
    QWidget *m_banner;
    QLabel *m_bannerText;
    QHBoxLayout *m_bannerButtons;
    QVBoxLayout *m_layout;
};
