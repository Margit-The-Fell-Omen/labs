#pragma once

#include "app.h"
#include "business.h"
#include "catalog.h"
#include "ui.h"

#include <windows.h>

#include <string>
#include <vector>

struct RecordValues {
    std::vector<std::wstring> values;
    std::vector<bool> nulls;
};

class ModalDialog {
public:
    ModalDialog(HWND parent, const std::wstring &title, int width, int height,
                std::wstring captureName = L"");
    virtual ~ModalDialog() = default;

    INT_PTR Show();

protected:
    virtual bool OnCreate() = 0;
    virtual bool OnCommand(int id, int code) = 0;
    virtual bool OnOk() { return false; }
    virtual void OnSize(int width, int height) {}
    virtual bool OnClose() { return true; }
    virtual HBRUSH OnCtlColor(HDC dc, HWND control, UINT message);

    void Close(INT_PTR result);
    void SetCapturePath(const std::wstring &name) { captureName_ = name; }

    HWND hwnd_ = nullptr;
    HWND parent_ = nullptr;
    int width_ = 0;
    int height_ = 0;

private:
    static LRESULT CALLBACK WndProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam);
    static void RegisterClass(HINSTANCE instance);

    std::wstring title_;
    std::wstring captureName_;
    bool done_ = false;
    INT_PTR result_ = 0;
};

class ConnectionDialog : public ModalDialog {
public:
    explicit ConnectionDialog(HWND parent, const ConnParams &initial);
    const ConnParams &Params() const { return params_; }

protected:
    bool OnCreate() override;
    bool OnCommand(int id, int code) override;
    bool OnOk() override;

private:
    ConnParams params_;
    HWND hostEdit_ = nullptr;
    HWND portEdit_ = nullptr;
    HWND databaseEdit_ = nullptr;
    HWND userEdit_ = nullptr;
    HWND passwordEdit_ = nullptr;

    enum : int {
        IdHost = 7001,
        IdPort = 7002,
        IdDatabase = 7003,
        IdUser = 7004,
        IdPassword = 7005,
        IdTest = 7006
    };
};

class RecordDialog : public ModalDialog {
public:
    RecordDialog(HWND parent, const TableSchema &schema, const RecordValues &initial,
                 bool editing, std::wstring captureName = L"");
    const RecordValues &Values() const { return values_; }

protected:
    bool OnCreate() override;
    bool OnCommand(int id, int code) override;
    bool OnOk() override;

private:
    bool IsLongText(const ColumnInfo &column) const;
    bool IsNumericType(const ColumnInfo &column) const;

    TableSchema schema_;
    RecordValues values_;
    bool editing_ = false;
    std::vector<HWND> edits_;
    std::vector<HWND> nullChecks_;
    int rowHeight_ = 34;
    int firstRowY_ = 92;
};

class FieldDialog : public ModalDialog {
public:
    enum Mode { Add = 0, Rename = 1, Drop = 2 };

    FieldDialog(HWND parent, const TableSchema &schema, int mode,
                std::wstring captureName = L"");
    const std::wstring &Name() const { return name_; }
    const std::wstring &Type() const { return type_; }
    const std::wstring &OldName() const { return oldName_; }
    int ModeValue() const { return mode_; }

protected:
    bool OnCreate() override;
    bool OnCommand(int id, int code) override;
    bool OnOk() override;

private:
    TableSchema schema_;
    int mode_ = Add;
    std::wstring name_;
    std::wstring type_ = L"VARCHAR(255)";
    std::wstring oldName_;
    HWND nameEdit_ = nullptr;
    HWND typeCombo_ = nullptr;
    HWND oldCombo_ = nullptr;

    enum : int {
        IdName = 7201,
        IdType = 7202,
        IdOld = 7203
    };
};

class PaymentDialog : public ModalDialog {
public:
    explicit PaymentDialog(HWND parent, std::wstring captureName = L"");
    const PaymentResult &Result() const { return result_; }

protected:
    bool OnCreate() override;
    bool OnCommand(int id, int code) override;
    bool OnOk() override;

private:
    void UpdateInfo();
    long long SelectedTaxpayer() const;

    DebtSummary summary_;
    PaymentResult result_;
    HWND taxpayerCombo_ = nullptr;
    HWND dateEdit_ = nullptr;
    HWND amountEdit_ = nullptr;
    HWND currencyCombo_ = nullptr;
    HWND commentEdit_ = nullptr;
    HWND infoLabel_ = nullptr;

    enum : int {
        IdTaxpayer = 7301,
        IdDate = 7302,
        IdAmount = 7303,
        IdCurrency = 7304,
        IdComment = 7305,
        IdInfo = 7306
    };
};

class AssessmentDialog : public ModalDialog {
public:
    explicit AssessmentDialog(HWND parent, std::wstring captureName = L"");
    const AssessmentResult &Result() const { return result_; }

protected:
    bool OnCreate() override;
    bool OnCommand(int id, int code) override;
    bool OnOk() override;

private:
    void UpdatePreview();
    long long SelectedReturn() const;
    int SelectedRate() const;

    std::vector<ReturnOption> returns_;
    AssessmentResult result_;
    HWND returnCombo_ = nullptr;
    HWND taxCombo_ = nullptr;
    HWND dateEdit_ = nullptr;
    HWND previewLabel_ = nullptr;

    enum : int {
        IdReturn = 7401,
        IdTax = 7402,
        IdDate = 7403,
        IdPreview = 7404
    };
};
