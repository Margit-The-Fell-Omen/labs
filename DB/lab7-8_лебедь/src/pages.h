#pragma once

#include "app.h"
#include "business.h"
#include "catalog.h"
#include "ui.h"

#include <windows.h>

#include <memory>
#include <string>
#include <vector>

class MainWindow;

enum class NodeKind {
    None = 0,
    Dashboard = 1,
    Table = 2,
    Query = 3,
    Business = 4
};

class Page {
public:
    explicit Page(MainWindow *owner) : owner_(owner) {}
    virtual ~Page() = default;

    static void RegisterClass(HINSTANCE instance);
    void Create(HWND parent, int id);
    void Show(bool visible);
    void Move(int x, int y, int width, int height);
    HWND Handle() const { return hwnd_; }
    virtual void Activate() {}
    virtual void Refresh() { Activate(); }

protected:
    virtual bool OnCreate() = 0;
    virtual void OnSize(int width, int height) = 0;
    virtual void OnPaint(HDC dc) {}
    virtual bool OnCommand(int id, int code) { return false; }
    virtual bool OnNotify(NMHDR *header) { return false; }
    virtual HBRUSH OnCtlColor(HDC dc, HWND control, UINT message);

    MainWindow *owner_ = nullptr;
    HWND hwnd_ = nullptr;

private:
    static LRESULT CALLBACK WndProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam);
};

class DashboardPage : public Page {
public:
    explicit DashboardPage(MainWindow *owner) : Page(owner) {}
    void Activate() override;

protected:
    bool OnCreate() override;
    void OnSize(int width, int height) override;
    void OnPaint(HDC dc) override;

private:
    void Reload();

    HWND paymentsList_ = nullptr;
    long long taxpayerCount_ = 0;
    long long returnCount_ = 0;
    long long paymentCount_ = 0;
    double debt_ = 0.0;
    double paid_ = 0.0;
};

class TablePage : public Page {
public:
    TablePage(MainWindow *owner, size_t index) : Page(owner), index_(index) {}
    void Activate() override;
    void OpenAddRecord();
    void OpenEditFirstRow();
    void OpenFieldDialog(int mode);
    bool ExportToFile(const std::wstring &path);

protected:
    bool OnCreate() override;
    void OnSize(int width, int height) override;
    void OnPaint(HDC dc) override;
    bool OnCommand(int id, int code) override;
    bool OnNotify(NMHDR *header) override;
    HBRUSH OnCtlColor(HDC dc, HWND control, UINT message) override;

private:
    void Reload();
    void ApplyFilter();
    void OpenRecordDialog(size_t rowIndex, bool editing);
    void DeleteSelected();
    void ShowFieldMenu();
    void ExportDialog();
    void UpdateStatus();
    int SelectedVisibleRow() const;
    void InvalidateStatus();
    std::string BuildWhereForRow(size_t row) const;

    size_t index_ = 0;
    TableInfo table_;
    TableSchema schema_;
    ResultSet data_;
    std::vector<size_t> visible_;
    bool metadataLoaded_ = false;
    bool statusError_ = false;

    HWND addButton_ = nullptr;
    HWND editButton_ = nullptr;
    HWND deleteButton_ = nullptr;
    HWND fieldsButton_ = nullptr;
    HWND exportButton_ = nullptr;
    HWND searchLabel_ = nullptr;
    HWND searchEdit_ = nullptr;
    HWND list_ = nullptr;
    HWND status_ = nullptr;

    enum : int {
        IdAdd = 4001,
        IdEdit = 4002,
        IdDelete = 4003,
        IdFields = 4004,
        IdExport = 4005,
        IdSearch = 4010,
        IdList = 4020,
        IdStatus = 4030
    };
};

class QueryPage : public Page {
public:
    QueryPage(MainWindow *owner, size_t index) : Page(owner), index_(index) {}
    void Activate() override;
    bool ExportToFile(const std::wstring &path);

protected:
    bool OnCreate() override;
    void OnSize(int width, int height) override;
    void OnPaint(HDC dc) override;
    bool OnCommand(int id, int code) override;
    HBRUSH OnCtlColor(HDC dc, HWND control, UINT message) override;

private:
    void Execute();
    void ExportDialog();

    size_t index_ = 0;
    QueryInfo query_;
    ResultSet result_;
    bool error_ = false;
    int elapsedMs_ = 0;

    HWND runButton_ = nullptr;
    HWND exportButton_ = nullptr;
    HWND sqlLabel_ = nullptr;
    HWND sqlEdit_ = nullptr;
    HWND list_ = nullptr;
    HWND status_ = nullptr;

    enum : int {
        IdRun = 5001,
        IdExport = 5002,
        IdSql = 5010,
        IdList = 5020,
        IdStatus = 5030
    };
};

class BusinessPage : public Page {
public:
    explicit BusinessPage(MainWindow *owner) : Page(owner) {}
    void Activate() override;
    void OpenPaymentDialog();
    void OpenAssessmentDialog();

protected:
    bool OnCreate() override;
    void OnSize(int width, int height) override;
    void OnPaint(HDC dc) override;
    bool OnCommand(int id, int code) override;
    HBRUSH OnCtlColor(HDC dc, HWND control, UINT message) override;

private:
    void Reload();

    DebtSummary summary_;
    bool error_ = false;

    HWND paymentButton_ = nullptr;
    HWND assessmentButton_ = nullptr;
    HWND refreshButton_ = nullptr;
    HWND list_ = nullptr;
    HWND status_ = nullptr;

    enum : int {
        IdPayment = 6001,
        IdAssessment = 6002,
        IdRefresh = 6003,
        IdList = 6020,
        IdStatus = 6030
    };
};

class MainWindow {
public:
    MainWindow(HINSTANCE instance, std::wstring configPath);
    ~MainWindow();

    bool Create();
    void Show(int command);
    HWND Handle() const { return hwnd_; }
    void MessageLoop();
    void SelectNode(NodeKind kind, int index);
    void SetStatus(const std::wstring &text);
    void RefreshCurrent();
    Page *CurrentPage() const { return current_; }
    bool IsTablePage() const;
    bool IsQueryPage() const;
    bool IsBusinessPage() const;
    void OpenConnectionDialog();
    void StartScreenshotSequence();

private:
    static LRESULT CALLBACK WndProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam);
    bool OnCreate();
    void OnSize();
    void OnCommand(int id, int code);
    void OnNotify(NMHDR *header);
    void OnTimer(UINT_PTR timerId);
    void BuildMenu();
    void BuildTree();
    void CreatePages();
    void SelectTreeItem(NodeKind kind, int index);
    void ApplyNode(NodeKind kind, int index);
    void UpdateMenuState();
    void SaveConfiguration();
    void Capture(const std::wstring &name);
    void ScreenshotStep();
    void ReloadScreenshotTimer();

    HINSTANCE instance_ = nullptr;
    HWND hwnd_ = nullptr;
    HMENU menu_ = nullptr;
    HACCEL accelerator_ = nullptr;
    HWND tree_ = nullptr;
    HWND statusBar_ = nullptr;
    std::wstring configPath_;

    std::vector<std::unique_ptr<Page>> pages_;
    DashboardPage *dashboard_ = nullptr;
    std::vector<TablePage *> tablePages_;
    std::vector<QueryPage *> queryPages_;
    BusinessPage *business_ = nullptr;
    Page *current_ = nullptr;
    NodeKind currentKind_ = NodeKind::None;
    int currentIndex_ = -1;

    int screenshotStep_ = 0;
    UINT_PTR screenshotTimer_ = 0;
};

std::wstring NodeTitle(NodeKind kind, int index);
