// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Excel's objects for VBA (excel_session.h): Application and the global
// namespace, Workbooks, Workbook, Sheets/Worksheets, Worksheet, Range with
// its Font and Interior, Names and Name, WorksheetFunction. Each holds the
// session state and what it stands for (a sheet by identity, a range).
// Members arrive upper-cased (vba_object.h); what Excel has and these do
// not raises error 438 naming the member. Internal to calc_vba.

#include "excel_state.h"

namespace QindaOffice::CalcVba {

class RangeObject final : public Object {
public:
    RangeObject(std::shared_ptr<SessionState> st, const Calc::Sheet *sheet, const Calc::CellRange &range);
    [[nodiscard]] QString typeName() const override { return QStringLiteral("Range"); }
    Value invoke(Vba::Interpreter &vm, const QString &name, const Args &args) override;
    void assign(Vba::Interpreter &vm, const QString &name, const Args &args, const Value &value, bool isSet) override;
    Value defaultGet(Vba::Interpreter &vm, const Args &args) override;
    void defaultAssign(Vba::Interpreter &vm, const Args &args, const Value &value) override;
    QList<Value> enumerate(Vba::Interpreter &vm) override;
    [[nodiscard]] bool hasMember(const QString &name) const override;

    [[nodiscard]] const Calc::Sheet *sheetPtr() const { return m_st->sheetByIdentity(m_sheetIdentity); }
    // AGENT-GUARD (D-139): single-rectangle consumers must refuse multiple
    // areas, never use their bounding box or silently edit just the first.
    [[nodiscard]] Calc::CellRange range() const;
    [[nodiscard]] const QList<Calc::CellRange> &areas() const { refresh(); return m_areas; }
    [[nodiscard]] qint64 cellCount() const;
    [[nodiscard]] bool contains(const Calc::CellAddr &) const;
    [[nodiscard]] Value areaAt(qsizetype index) const;
    // Range.Rows / Range.Columns: the same cells counted, indexed and
    // enumerated by row or by column.
    enum class View { Cells, Rows, Columns };
    RangeObject(std::shared_ptr<SessionState>, const Calc::Sheet *, const QList<Calc::CellRange> &, View);
    void setView(View view) { m_view = view; }

    // excel_range.cpp: values and navigation.
    Value values(bool value2) const;
    void setValues(const Value &value);
    Value formulas(bool r1c1) const;
    void setFormulas(const Value &value, bool r1c1);
    Value cellAt(qint64 row, qint64 col) const; // Cells(r, c) / Item, relative and 1-based
    Value end(qint64 direction) const;
    Value currentRegion() const;
    // Edits: clear/select/merge/comment in excel_range_edit.cpp; native
    // structure, transfer and data operations have their own files.
    void clear(bool contents, bool formats);
    void insertOrDelete(bool insert, const Value &shift, const Value &origin);
    // What copyTo writes: formulas and constants (shifted like a copy, or
    // unchanged like a cut), computed values only, and the formats.
    enum CopyWhat { CopyFormulas = 1, CopyValues = 2, CopyFormats = 4, CopyAsCut = 8 };
    void copyTo(const Calc::Sheet *sheet, const Calc::CellAddr &at, int what);
    void pasteBlock(const CalcTransfer::ClipBlock &, const CalcTransfer::PasteOptions &);
    Value transfer(Vba::Interpreter &, const QString &, const Args &);
    Value sort(const Args &args);
    Value autoFilter(const Args &args);
    Value find(const Args &args, bool next, bool previous);
    void select(bool activate);
    // excel_range_format.cpp: styles and geometry.
    void patchStyle(const std::function<void(Calc::CellStyle &)> &patch);
    [[nodiscard]] Calc::CellStyle styleOf() const; // the first cell's
    [[nodiscard]] std::optional<Value> styleProperty(const QString &name) const;
    bool setStyleProperty(const QString &name, const Value &value);
    [[nodiscard]] std::optional<Value> geometry(const QString &name) const;
    bool setGeometry(const QString &name, const Value &value);
    // Copy, Cut, PasteSpecial, Merge, UnMerge, AddComment, ClearComments,
    // Name (excel_range_edit.cpp).
    Value invokeEdit(Vba::Interpreter &vm, const QString &name, const Args &args);
    void autoFit();

private:
    void refresh() const;
    [[nodiscard]] Calc::Sheet &sheet() const { return m_st->sheet(sheetPtr()); }
    [[nodiscard]] qint32 sheetIndex() const;
    std::shared_ptr<SessionState> m_st;
    QUuid m_sheetIdentity;
    mutable Calc::CellRange m_range;
    mutable QList<Calc::CellRange> m_areas;
    QList<Calc::CellRange> m_originalAreas;
    Calc::RangeRevision m_originalRevision;
    mutable Calc::RangeRevision m_resolvedRevision;
    View m_view = View::Cells;
    [[nodiscard]] Value item(const Args &args) const;
    [[nodiscard]] Value cellValue(qint32 sheet, const Calc::CellAddr &addr, bool value2) const;
    void writeCell(qint32 sheet, const Calc::CellAddr &addr, const Value &value);
    void refuseArrayPart() const;
};

[[nodiscard]] std::shared_ptr<Object> areaCollection(const std::shared_ptr<RangeObject> &);
// A union of rectangles without duplicate cells; exact neighboring rectangles
// may coalesce, but a gap must never turn into an included cell.
[[nodiscard]] QList<Calc::CellRange> unionAreas(const QList<Calc::CellRange> &);

// Range.Font and Range.Interior.
class FormatObject final : public Object {
public:
    FormatObject(std::shared_ptr<RangeObject> range, bool font);
    [[nodiscard]] QString typeName() const override { return m_font ? QStringLiteral("Font") : QStringLiteral("Interior"); }
    Value invoke(Vba::Interpreter &vm, const QString &name, const Args &args) override;
    void assign(Vba::Interpreter &vm, const QString &name, const Args &args, const Value &value, bool isSet) override;
    [[nodiscard]] bool hasMember(const QString &name) const override;

private:
    std::shared_ptr<RangeObject> m_range;
    bool m_font;
};

class SheetObject final : public Object {
public:
    SheetObject(std::shared_ptr<SessionState> st, const Calc::Sheet *sheet);
    [[nodiscard]] QString typeName() const override { return QStringLiteral("Worksheet"); }
    Value invoke(Vba::Interpreter &vm, const QString &name, const Args &args) override;
    void assign(Vba::Interpreter &vm, const QString &name, const Args &args, const Value &value, bool isSet) override;
    [[nodiscard]] bool hasMember(const QString &name) const override;
    [[nodiscard]] const Calc::Sheet *sheetPtr() const { return m_st->sheetByIdentity(m_sheetIdentity); }

private:
    // AGENT-NOTE: undo rebuilds the workbook's sheets; a sheet object kept
    // in a module variable (or a document module's Me) finds its sheet
    // again by its internal identity, without retargeting a replacement.
    void relocate();
    std::shared_ptr<SessionState> m_st;
    const Calc::Sheet *m_sheet;
    QUuid m_sheetIdentity;
};

// Sheets (every sheet) or Worksheets (no chart sheets).
class SheetsObject final : public Object {
public:
    SheetsObject(std::shared_ptr<SessionState> st, bool worksheetsOnly);
    [[nodiscard]] QString typeName() const override { return m_worksheetsOnly ? QStringLiteral("Sheets") : QStringLiteral("Sheets"); }
    Value invoke(Vba::Interpreter &vm, const QString &name, const Args &args) override;
    Value defaultGet(Vba::Interpreter &vm, const Args &args) override;
    QList<Value> enumerate(Vba::Interpreter &vm) override;
    [[nodiscard]] bool hasMember(const QString &name) const override;

private:
    [[nodiscard]] QList<qint32> members() const;
    std::shared_ptr<SessionState> m_st;
    bool m_worksheetsOnly;
};

class WorkbookObject final : public Object {
public:
    explicit WorkbookObject(std::shared_ptr<SessionState> st);
    [[nodiscard]] QString typeName() const override { return QStringLiteral("Workbook"); }
    Value invoke(Vba::Interpreter &vm, const QString &name, const Args &args) override;
    void assign(Vba::Interpreter &vm, const QString &name, const Args &args, const Value &value, bool isSet) override;
    [[nodiscard]] bool hasMember(const QString &name) const override;

private:
    std::shared_ptr<SessionState> m_st;
};

class NamesObject final : public Object {
public:
    explicit NamesObject(std::shared_ptr<SessionState> st);
    [[nodiscard]] QString typeName() const override { return QStringLiteral("Names"); }
    Value invoke(Vba::Interpreter &vm, const QString &name, const Args &args) override;
    Value defaultGet(Vba::Interpreter &vm, const Args &args) override;
    QList<Value> enumerate(Vba::Interpreter &vm) override;
    [[nodiscard]] bool hasMember(const QString &name) const override;

private:
    std::shared_ptr<SessionState> m_st;
};

class NameObject final : public Object {
public:
    NameObject(std::shared_ptr<SessionState> st, QString name);
    [[nodiscard]] QString typeName() const override { return QStringLiteral("Name"); }
    Value invoke(Vba::Interpreter &vm, const QString &name, const Args &args) override;
    void assign(Vba::Interpreter &vm, const QString &name, const Args &args, const Value &value, bool isSet) override;
    Value defaultGet(Vba::Interpreter &vm, const Args &args) override;
    [[nodiscard]] bool hasMember(const QString &name) const override;

private:
    std::shared_ptr<SessionState> m_st;
    QString m_name;
};

class FunctionsObject final : public Object { // WorksheetFunction
public:
    explicit FunctionsObject(std::shared_ptr<SessionState> st);
    [[nodiscard]] QString typeName() const override { return QStringLiteral("WorksheetFunction"); }
    Value invoke(Vba::Interpreter &vm, const QString &name, const Args &args) override;
    [[nodiscard]] bool hasMember(const QString &name) const override;

private:
    std::shared_ptr<SessionState> m_st;
};

// Application, and the global namespace (Application's members without
// "Application." — Range, Cells, ActiveSheet, …).
class ApplicationObject final : public Object {
public:
    ApplicationObject(std::shared_ptr<SessionState> st, bool global);
    [[nodiscard]] QString typeName() const override { return QStringLiteral("Application"); }
    Value invoke(Vba::Interpreter &vm, const QString &name, const Args &args) override;
    void assign(Vba::Interpreter &vm, const QString &name, const Args &args, const Value &value, bool isSet) override;
    Value defaultGet(Vba::Interpreter &vm, const Args &args) override;
    [[nodiscard]] bool hasMember(const QString &name) const override;

private:
    std::shared_ptr<SessionState> m_st;
    bool m_global;
};

// Workbooks: this workbook alone (others cannot be opened from a macro).
class WorkbooksObject final : public Object {
public:
    explicit WorkbooksObject(std::shared_ptr<SessionState> st);
    [[nodiscard]] QString typeName() const override { return QStringLiteral("Workbooks"); }
    Value invoke(Vba::Interpreter &vm, const QString &name, const Args &args) override;
    Value defaultGet(Vba::Interpreter &vm, const Args &args) override;
    QList<Value> enumerate(Vba::Interpreter &vm) override;
    [[nodiscard]] bool hasMember(const QString &name) const override;

private:
    std::shared_ptr<SessionState> m_st;
};

// WorksheetFunction's evaluation (excel_functions.cpp), shared with the UDFs.
[[nodiscard]] Value callWorksheetFunction(SessionState &st, const QString &name, const Args &args, Vba::Interpreter &vm);
// Application.Evaluate / [A1]: a formula's value, or the Range it names.
[[nodiscard]] Value evaluateFormula(SessionState &st, const QString &text);

} // namespace QindaOffice::CalcVba
