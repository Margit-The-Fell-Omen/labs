#!/usr/bin/env python3
"""Сборка отчёта по лабораторным работам №7–8 (DOCX)."""

from __future__ import annotations

import re
from pathlib import Path

from docx import Document
from docx.enum.section import WD_SECTION
from docx.enum.table import WD_ALIGN_VERTICAL, WD_TABLE_ALIGNMENT
from docx.enum.text import WD_ALIGN_PARAGRAPH, WD_BREAK
from docx.oxml import OxmlElement
from docx.oxml.ns import qn
from docx.shared import Cm, Pt, RGBColor

ROOT = Path(__file__).resolve().parents[1]
REPORT = ROOT / "report"
IMAGES = REPORT / "images"
SHOTS = REPORT / "screenshots"
OUT_DOCX = REPORT / "Отчёт_ЛР7-8_Лебедь.docx"

BODY_FONT = "Times New Roman"
MONO_FONT = "Liberation Mono"
INK = RGBColor(0x1F, 0x29, 0x37)
MUTED = RGBColor(0x55, 0x61, 0x70)
ACCENT = RGBColor(0x1D, 0x4E, 0xD8)

doc = Document()


# ---------------------------------------------------------------------------
# Базовое оформление
# ---------------------------------------------------------------------------

def set_run_font(run, name=BODY_FONT, size=14, bold=None, italic=None, color=None):
    run.font.name = name
    run.font.size = Pt(size)
    if bold is not None:
        run.bold = bold
    if italic is not None:
        run.italic = italic
    if color is not None:
        run.font.color.rgb = color
    rpr = run._element.get_or_add_rPr()
    rfonts = rpr.find(qn("w:rFonts"))
    if rfonts is None:
        rfonts = OxmlElement("w:rFonts")
        rpr.insert(0, rfonts)
    for attr in ("w:ascii", "w:hAnsi", "w:cs", "w:eastAsia"):
        rfonts.set(qn(attr), name)


def set_cell_shading(cell, fill):
    tc_pr = cell._tc.get_or_add_tcPr()
    shd = OxmlElement("w:shd")
    shd.set(qn("w:val"), "clear")
    shd.set(qn("w:color"), "auto")
    shd.set(qn("w:fill"), fill)
    tc_pr.append(shd)


def repeat_table_header(row):
    tr_pr = row._tr.get_or_add_trPr()
    header = OxmlElement("w:tblHeader")
    header.set(qn("w:val"), "true")
    tr_pr.append(header)


def prevent_row_split(row):
    tr_pr = row._tr.get_or_add_trPr()
    cant = OxmlElement("w:cantSplit")
    cant.set(qn("w:val"), "true")
    tr_pr.append(cant)


def add_page_number(paragraph):
    run = paragraph.add_run()
    set_run_font(run, size=14)
    begin = OxmlElement("w:fldChar")
    begin.set(qn("w:fldCharType"), "begin")
    instr = OxmlElement("w:instrText")
    instr.set(qn("xml:space"), "preserve")
    instr.text = " PAGE "
    end = OxmlElement("w:fldChar")
    end.set(qn("w:fldCharType"), "end")
    run._r.append(begin)
    run._r.append(instr)
    run._r.append(end)


def set_columns(section, number, space=340):
    sect_pr = section._sectPr
    cols = sect_pr.find(qn("w:cols"))
    if cols is None:
        cols = OxmlElement("w:cols")
        sect_pr.append(cols)
    cols.set(qn("w:num"), str(number))
    cols.set(qn("w:space"), str(space))


def add_paragraph(text="", *, size=14, bold=False, italic=False, align=None,
                  indent=True, before=0, after=6, line=1.0, keep_next=False,
                  color=None, style="Body Text"):
    paragraph = doc.add_paragraph(style=style)
    if align is not None:
        paragraph.alignment = align
    paragraph.paragraph_format.first_line_indent = Cm(1.25 if indent else 0)
    paragraph.paragraph_format.space_before = Pt(before)
    paragraph.paragraph_format.space_after = Pt(after)
    paragraph.paragraph_format.line_spacing = line
    paragraph.paragraph_format.keep_with_next = keep_next
    if text:
        run = paragraph.add_run(text)
        set_run_font(run, size=size, bold=bold, italic=italic, color=color)
    return paragraph


def add_heading1(text, page_break=True):
    paragraph = doc.add_paragraph(style="Normal")
    if page_break:
        paragraph.paragraph_format.page_break_before = True
    paragraph.alignment = WD_ALIGN_PARAGRAPH.LEFT
    paragraph.paragraph_format.first_line_indent = Cm(1.25)
    paragraph.paragraph_format.space_before = Pt(0)
    paragraph.paragraph_format.space_after = Pt(0)
    paragraph.paragraph_format.line_spacing = 1.0
    paragraph.paragraph_format.keep_with_next = True
    run = paragraph.add_run(text.upper())
    set_run_font(run, size=14, bold=True)
    blank = doc.add_paragraph(style="Normal")
    blank.paragraph_format.first_line_indent = Cm(0)
    blank.paragraph_format.space_after = Pt(0)
    blank.paragraph_format.line_spacing = 1.0
    return paragraph


def add_heading2(text):
    paragraph = doc.add_paragraph(style="Normal")
    paragraph.alignment = WD_ALIGN_PARAGRAPH.LEFT
    paragraph.paragraph_format.first_line_indent = Cm(1.25)
    paragraph.paragraph_format.space_before = Pt(0)
    paragraph.paragraph_format.space_after = Pt(0)
    paragraph.paragraph_format.line_spacing = 1.0
    paragraph.paragraph_format.keep_with_next = True
    run = paragraph.add_run(text)
    set_run_font(run, size=14, bold=True)
    blank = doc.add_paragraph(style="Normal")
    blank.paragraph_format.first_line_indent = Cm(0)
    blank.paragraph_format.space_after = Pt(0)
    blank.paragraph_format.line_spacing = 1.0
    return paragraph


def add_bullet(text, size=14):
    paragraph = doc.add_paragraph(style="Body Text")
    paragraph.paragraph_format.first_line_indent = Cm(1.25)
    paragraph.paragraph_format.left_indent = Cm(0)
    paragraph.paragraph_format.space_before = Pt(0)
    paragraph.paragraph_format.space_after = Pt(0)
    paragraph.paragraph_format.line_spacing = 1.0
    paragraph.alignment = WD_ALIGN_PARAGRAPH.JUSTIFY
    run = paragraph.add_run("– " + text)
    set_run_font(run, size=size)


def add_numbered(items):
    for index, text in enumerate(items, start=1):
        paragraph = doc.add_paragraph(style="Body Text")
        paragraph.paragraph_format.first_line_indent = Cm(1.25)
        paragraph.paragraph_format.left_indent = Cm(0)
        paragraph.paragraph_format.space_before = Pt(0)
        paragraph.paragraph_format.space_after = Pt(0)
        paragraph.paragraph_format.line_spacing = 1.0
        paragraph.alignment = WD_ALIGN_PARAGRAPH.JUSTIFY
        run = paragraph.add_run(f"{index}. {text}")
        set_run_font(run, size=14)


def add_caption(text, keep_next=False):
    paragraph = doc.add_paragraph(style="Normal")
    paragraph.alignment = WD_ALIGN_PARAGRAPH.CENTER
    paragraph.paragraph_format.first_line_indent = Cm(0)
    paragraph.paragraph_format.left_indent = Cm(0)
    paragraph.paragraph_format.space_before = Pt(4)
    paragraph.paragraph_format.space_after = Pt(6)
    paragraph.paragraph_format.line_spacing = 1.0
    paragraph.paragraph_format.keep_with_next = keep_next
    run = paragraph.add_run(text)
    set_run_font(run, size=14)


def add_figure(filename, width_cm, caption):
    path = IMAGES / filename
    if not path.exists():
        path = SHOTS / filename
    if not path.exists():
        raise FileNotFoundError(path)
    paragraph = doc.add_paragraph(style="Normal")
    paragraph.alignment = WD_ALIGN_PARAGRAPH.CENTER
    paragraph.paragraph_format.first_line_indent = Cm(0)
    paragraph.paragraph_format.left_indent = Cm(0)
    paragraph.paragraph_format.space_before = Pt(0)
    paragraph.paragraph_format.space_after = Pt(0)
    paragraph.paragraph_format.line_spacing = 1.0
    paragraph.paragraph_format.keep_with_next = True
    run = paragraph.add_run()
    run.add_picture(str(path), width=Cm(width_cm))
    add_caption(caption)


def add_table_caption(text):
    add_caption(text, keep_next=True)


def add_table(headers, rows, caption, widths_cm=None, font_size=12):
    add_table_caption(caption)
    table = doc.add_table(rows=1, cols=len(headers))
    table.style = "Table Grid"
    table.alignment = WD_TABLE_ALIGNMENT.CENTER
    table.autofit = widths_cm is None
    header_cells = table.rows[0].cells
    for index, header in enumerate(headers):
        cell = header_cells[index]
        cell.text = ""
        paragraph = cell.paragraphs[0]
        paragraph.alignment = WD_ALIGN_PARAGRAPH.CENTER
        paragraph.paragraph_format.first_line_indent = Cm(0)
        paragraph.paragraph_format.left_indent = Cm(0)
        paragraph.paragraph_format.space_before = Pt(1)
        paragraph.paragraph_format.space_after = Pt(1)
        paragraph.paragraph_format.line_spacing = 1.0
        run = paragraph.add_run(str(header))
        set_run_font(run, size=font_size, bold=True)
    repeat_table_header(table.rows[0])
    prevent_row_split(table.rows[0])
    for row_index, row in enumerate(rows):
        cells = table.add_row().cells
        for column_index, value in enumerate(row):
            cell = cells[column_index]
            cell.text = ""
            cell.vertical_alignment = WD_ALIGN_VERTICAL.CENTER
            paragraph = cell.paragraphs[0]
            paragraph.paragraph_format.first_line_indent = Cm(0)
            paragraph.paragraph_format.left_indent = Cm(0)
            paragraph.paragraph_format.space_before = Pt(1)
            paragraph.paragraph_format.space_after = Pt(1)
            paragraph.paragraph_format.line_spacing = 1.0
            paragraph.alignment = WD_ALIGN_PARAGRAPH.LEFT
            if column_index > 0 and len(str(value)) < 18:
                paragraph.alignment = WD_ALIGN_PARAGRAPH.CENTER
            run = paragraph.add_run(str(value))
            set_run_font(run, size=font_size)
        prevent_row_split(table.rows[-1])
    for row in table.rows[:-1]:
        for cell in row.cells:
            for cell_paragraph in cell.paragraphs:
                cell_paragraph.paragraph_format.keep_with_next = True
    if widths_cm:
        for row in table.rows:
            for index, width in enumerate(widths_cm):
                row.cells[index].width = Cm(width)
    spacer = doc.add_paragraph(style="Normal")
    spacer.paragraph_format.first_line_indent = Cm(0)
    spacer.paragraph_format.space_after = Pt(0)
    spacer.paragraph_format.line_spacing = 1.0


def add_code(text, size=12, caption=None, left_indent=1.0, first_indent=1.25):
    if caption:
        add_table_caption(caption)
    for line in text.splitlines():
        paragraph = doc.add_paragraph(style="Body Text")
        paragraph.paragraph_format.first_line_indent = Cm(first_indent)
        paragraph.paragraph_format.left_indent = Cm(left_indent)
        paragraph.paragraph_format.right_indent = Cm(0)
        paragraph.paragraph_format.space_before = Pt(0)
        paragraph.paragraph_format.space_after = Pt(0)
        paragraph.paragraph_format.line_spacing = 1.0
        paragraph.alignment = WD_ALIGN_PARAGRAPH.LEFT
        run = paragraph.add_run(line or " ")
        set_run_font(run, name=MONO_FONT, size=size)


def add_code_lines(text, size=7.0):
    for line in text.splitlines():
        paragraph = doc.add_paragraph(style="Normal")
        paragraph.paragraph_format.first_line_indent = Cm(0)
        paragraph.paragraph_format.left_indent = Cm(0)
        paragraph.paragraph_format.space_before = Pt(0)
        paragraph.paragraph_format.space_after = Pt(0)
        paragraph.paragraph_format.line_spacing = 1.0
        run = paragraph.add_run(line.replace("\t", "    ") or " ")
        set_run_font(run, name=MONO_FONT, size=size)


# ---------------------------------------------------------------------------
# Параметры страницы
# ---------------------------------------------------------------------------

section = doc.sections[0]
section.top_margin = Cm(2.0)
section.bottom_margin = Cm(2.0)
section.left_margin = Cm(3.0)
section.right_margin = Cm(1.5)
section.page_width = Cm(21.0)
section.page_height = Cm(29.7)
section.header_distance = Cm(0.0)
section.footer_distance = Cm(1.0)
section.different_first_page_header_footer = True

style = doc.styles["Normal"]
style.font.name = BODY_FONT
style.font.size = Pt(14)
style.paragraph_format.line_spacing = 1.0
style.paragraph_format.space_before = Pt(0)
style.paragraph_format.space_after = Pt(0)
style.paragraph_format.first_line_indent = Cm(1.25)
style.paragraph_format.alignment = WD_ALIGN_PARAGRAPH.JUSTIFY

body_style = doc.styles["Body Text"]
body_style.base_style = style
body_style.paragraph_format.line_spacing = 1.0
body_style.paragraph_format.space_before = Pt(0)
body_style.paragraph_format.space_after = Pt(6)

# В предыдущих отчётах колонтитул сверху отсутствует, номер страницы — справа.
section.header.is_linked_to_previous = False
section.header.paragraphs[0].text = ""
section.first_page_header.is_linked_to_previous = False
section.first_page_header.paragraphs[0].text = ""

footer = section.footer
footer.is_linked_to_previous = False
footer_paragraph = footer.paragraphs[0]
footer_paragraph.text = ""
footer_paragraph.alignment = WD_ALIGN_PARAGRAPH.RIGHT
footer_paragraph.paragraph_format.first_line_indent = Cm(0)
add_page_number(footer_paragraph)

section.first_page_footer.is_linked_to_previous = False
section.first_page_footer.paragraphs[0].text = ""

# ---------------------------------------------------------------------------
# Титульный лист (оформление как в отчётах ЛР5–ЛР6)
# ---------------------------------------------------------------------------

def title_line(text="", *, bold=False, align=WD_ALIGN_PARAGRAPH.CENTER):
    paragraph = doc.add_paragraph(style="Normal")
    paragraph.alignment = align
    paragraph.paragraph_format.first_line_indent = Cm(0)
    paragraph.paragraph_format.left_indent = Cm(0)
    paragraph.paragraph_format.space_before = Pt(0)
    paragraph.paragraph_format.space_after = Pt(0)
    paragraph.paragraph_format.line_spacing = 1.0
    if text:
        run = paragraph.add_run(text)
        set_run_font(run, size=14, bold=bold)
    return paragraph


title_line("Министерство образования Республики Беларусь")
title_line("")
title_line("Учреждение образования")
title_line("«БЕЛОРУССКИЙ ГОСУДАРСТВЕННЫЙ УНИВЕРСИТЕТ")
title_line("ИНФОРМАТИКИ И РАДИОЭЛЕКТРОНИКИ»")
title_line("")
title_line("Факультет: Компьютерных систем и сетей", align=WD_ALIGN_PARAGRAPH.LEFT)
title_line("Кафедра: Электронных вычислительных машин", align=WD_ALIGN_PARAGRAPH.LEFT)
title_line("Дисциплина: Базы данных", align=WD_ALIGN_PARAGRAPH.LEFT)

for _ in range(7):
    title_line("")

title_line("ОТЧЁТ")
title_line("по лабораторным работам № 7–8")
title_line("на тему")
title_line("«Создание приложения для базы данных»", bold=True)

for _ in range(9):
    title_line("")

title_line("Студент:\t\t\t\t\t\t\t\tМ.В. Лебедь", align=WD_ALIGN_PARAGRAPH.LEFT)
title_line("")
title_line("Преподаватель:\t\t\t\t\t\t\tС.С. Силич", align=WD_ALIGN_PARAGRAPH.LEFT)

for _ in range(5):
    title_line("")
title_line("Минск 2026")

# ---------------------------------------------------------------------------
# 1 Цель и задачи
# ---------------------------------------------------------------------------

add_heading1("1 Цель и задачи")
add_paragraph(
    "Цель работы — разработать Windows-приложение для работы с базой данных "
    "tax_administration, которое обеспечивает просмотр и редактирование таблиц, "
    "добавление и удаление записей и полей, выполнение сохранённых запросов "
    "лабораторных работ №5–№6, бизнес-логику налогового учёта и экспорт "
    "таблиц и результатов запросов в файл Excel (.xlsx).")
add_paragraph("Для достижения цели были поставлены следующие задачи:")
add_numbered([
    "разработать схему взаимодействия Win32-приложения с PostgreSQL через libpq;",
    "реализовать просмотр, поиск, добавление, редактирование и удаление записей;",
    "реализовать изменение структуры таблиц: добавление, переименование и удаление полей;",
    "сохранить в каталоге приложения все запросы ЛР5–ЛР6 и исключить ввод произвольного SQL;",
    "добавить не менее трёх собственных аналитических запросов;",
    "реализовать бизнес-логику регистрации платежей и начисления налогов;",
    "реализовать экспорт таблиц и результатов запросов в .xlsx;",
    "проверить приложение автоматической самопроверкой и оформить руководство пользователя."
])

# ---------------------------------------------------------------------------
# 2 Теоретические сведения
# ---------------------------------------------------------------------------

add_heading1("2 Краткие теоретические сведения")
add_paragraph(
    "PostgreSQL — объектно-реляционная СУБД с поддержкой транзакций, внешних ключей, "
    "ограничений целостности и развитого языка SQL. Взаимодействие приложения с "
    "сервером в работе выполняется через клиентскую библиотеку libpq. Runtime MinGW "
    "скомпонован статически, а libpq.dll и зависимые DLL встроены в exe как "
    "RCDATA-ресурсы. При первом запуске они извлекаются в "
    "%LOCALAPPDATA%\\TaxAdministration\\lab7-8\\runtime, после чего libpq.dll "
    "загружается через LoadLibraryEx, а адреса функций PQconnectdb, PQexec, "
    "PQescapeLiteral, PQgetvalue и других получаются через GetProcAddress. "
    "В результате TaxAdmin.exe является самодостаточным файлом: рядом с ним не "
    "нужны DLL, хотя PostgreSQL остаётся отдельным сервером.")
add_paragraph(
    "Для интерфейса используется Win32 API. Основные элементы — TreeView для навигации, "
    "ListView для табличных данных, Edit для ввода, ComboBox для выбора значений, "
    "Button для действий и StatusBar для служебной информации. Все строки хранятся в "
    "UTF-16, а данные PostgreSQL передаются в UTF-8; преобразование выполняет "
    "MultiByteToWideChar / WideCharToMultiByte.")
add_paragraph(
    "Требование «не писать запрос в приложении» для ЛР5–ЛР6 реализовано через "
    "каталог сохранённых запросов QueryCatalog. SQL хранится в исходном коде, "
    "отображается в поле только для чтения и не может быть изменён пользователем. "
    "Кнопка «Выполнить» повторяет сохранённый запрос, а экспорт сохраняет его "
    "текущий результат.")
add_paragraph(
    "Файл .xlsx представляет собой ZIP-архив с OOXML-документами. В работе реализован "
    "собственный генератор: лист SpreadsheetML, стили, общие свойства документа и "
    "ZIP-контейнер с CRC32. Это позволило отказаться от сторонних библиотек и "
    "обеспечить переносимость проекта.")

# ---------------------------------------------------------------------------
# 3 База данных
# ---------------------------------------------------------------------------

add_heading1("3 Описание выполненного варианта задания")
add_heading2("3.1 Схема базы данных")
add_paragraph(
    "Используется база данных налогового учёта tax_administration, созданная в "
    "лабораторной работе №4. Схема содержит справочники инспекций, сотрудников и "
    "налогоплательщиков, а также транзакционные таблицы деклараций, начислений, "
    "платежей и распределения платежей. Схема включает следующие таблицы:")
add_bullet("tax_inspections(id, name, postal_code, address, phone_number) — "
           "справочник налоговых инспекций;")
add_bullet("employees(id, inspection_id, full_name, position, phone_number, "
           "birth_date) — сотрудники инспекций;")
add_bullet("taxpayers(id, inspection_id, name, phone_number, ownership_type) — "
           "налогоплательщики;")
add_bullet("tax_returns(id, taxpayer_id, employee_id, submission_date, "
           "total_amount, status, income_details) — налоговые декларации;")
add_bullet("tax_assessments(id, return_id, comment, penalty, tax_amount, "
           "filing_date) — начисления налогов;")
add_bullet("payments(id, taxpayer_id, payment_date, payment_amount, currency, "
           "comment) — платежи налогоплательщиков;")
add_bullet("payment_distributions(id, payment_id, assessment_id, payment_date, "
           "tax_name, kbk, distributed_amount) — распределение платежей;")
add_bullet("payment_declarations(payment_id, return_id, allocated_amount, "
           "link_date) — связь «платежи — декларации».")
add_paragraph(
    "ER-диаграмма схемы приведена на рисунке 3.1. Связи «один-ко-многим» соединяют "
    "инспекции с сотрудниками и налогоплательщиками, налогоплательщиков — с "
    "декларациями и платежами, декларации — с начислениями. Связь платежей и "
    "деклараций реализована таблицей payment_declarations с составным первичным "
    "ключом. Ограничения CHECK контролируют неотрицательность сумм, внешние ключи "
    "— ссылочную целостность, ON DELETE CASCADE удаляет зависимые строки.")
add_figure("er.png", 16.5, "Рисунок 3.1 — ER-диаграмма базы данных tax_administration")
add_paragraph(
    "Демонстрационный набор данных расширен по сравнению с ЛР4: добавлены "
    "налогоплательщик ООО «Горизонт», декларация без оплаты и частично "
    "распределённый платёж. В результате на бизнес-странице одновременно видны "
    "полностью закрытые расчёты, задолженность и нераспределённый остаток, что "
    "делает демонстрацию бизнес-логики наглядной. Все запросы ЛР5–ЛР6 сохранены "
    "без изменения текста.")

# ---------------------------------------------------------------------------
# 4 Архитектура
# ---------------------------------------------------------------------------

add_heading1("4 Архитектура приложения")
add_paragraph(
    "Приложение построено по слоям. Интерфейс Win32 API не содержит SQL-кода: "
    "он обращается к каталогу запросов и к слою доступа к данным. Бизнес-логика "
    "налогового контроля вынесена в отдельный модуль business.cpp и использует "
    "транзакции PostgreSQL. Генератор XLSX не зависит от интерфейса и получает "
    "готовый набор строк и заголовков.")
add_figure("architecture.png", 11.5,
           "Рисунок 4.1 — Архитектура приложения Tax Administration")
add_paragraph("Приложение состоит из следующих модулей:")
add_bullet("main.cpp — точка входа, параметры командной строки, запуск главного окна;")
add_bullet("app.* — шрифты, цвета, глобальные ресурсы;")
add_bullet("db.* — распаковка встроенной libpq, подключение, запросы, транзакции, экранирование;")
add_bullet("catalog.* — справочник таблиц, метаданные information_schema, 15 сохранённых запросов;")
add_bullet("business.* — сводка задолженности, регистрация платежа, распределение, начисление налога;")
add_bullet("xlsx.* — генерация OOXML и ZIP, стили, автофильтр, CRC32;")
add_bullet("ui.* — общие элементы управления, экспорт, диалог сохранения;")
add_bullet("pages.* — главное окно, обзор, страницы таблиц, запросов и бизнес-логики;")
add_bullet("dialogs.* — диалоги подключения, записи, поля, платежа и начисления;")
add_bullet("selftest.* — автоматическая проверка всех ключевых сценариев.")
add_paragraph(
    "Слой db.cpp загружает libpq.dll извлечённого встроенного runtime, из "
    "каталога программы или из C:\\Program Files\\PostgreSQL\\16\\bin. "
    "Соединение задаётся строкой conninfo; "
    "все значения экранируются. Для динамических имён таблиц и полей используется "
    "PQescapeIdentifier, для строковых значений — PQescapeLiteral. Это защищает "
    "приложение от ошибок при именах с заглавными буквами и специальными символами.")
add_paragraph(
    "Операции, изменяющие несколько таблиц, выполняются в транзакции. Класс "
    "PgTransaction при выходе из области видимости без commit выполняет ROLLBACK. "
    "Именно так работают регистрация платежа и начисление налога: при любой ошибке "
    "база остаётся в согласованном состоянии.")

# ---------------------------------------------------------------------------
# 5 Реализованный функционал
# ---------------------------------------------------------------------------

add_heading1("5 Реализованный функционал")

add_heading2("5.1 Главное окно и навигация")
add_paragraph(
    "Главное окно содержит левое дерево разделов, меню, панель состояния и рабочую "
    "область. Дерево включает обзор, восемь таблиц, запросы ЛР5, запросы ЛР6, "
    "дополнительные запросы и бизнес-логику. Панель состояния показывает версию "
    "PostgreSQL и параметры подключения. На рисунке 5.1 приведён обзор базы данных.")
add_figure("01_dashboard.png", 16.0, "Рисунок 5.1 — Обзор базы данных")

add_heading2("5.2 Просмотр и редактирование таблиц")
add_paragraph(
    "Страница таблицы загружает метаданные из information_schema.columns и данные "
    "запроса SELECT * FROM схема.таблица ORDER BY первичный_ключ. Заголовки столбцов "
    "показываются по-русски, исходное имя поля и тип отображаются в диалоге "
    "редактирования. Поиск фильтрует строки по всем столбцам без повторного запроса "
    "к серверу. На рисунке 5.2 показана таблица налогоплательщиков.")
add_figure("02_table_taxpayers.png", 16.0, "Рисунок 5.2 — Таблица налогоплательщиков")
add_paragraph(
    "Кнопка «+ Добавить запись» открывает форму, «Изменить» и двойной щелчок — "
    "форму редактирования, «Удалить» удаляет выбранные строки. Для каждой колонки "
    "можно установить NULL. Поля первичного ключа при редактировании блокируются, "
    "а для новых записей SERIAL-поля не вводятся — их формирует sequence. "
    "На рисунке 5.3 приведён пример таблицы платежей.")
add_figure("03_table_payments.png", 16.0, "Рисунок 5.3 — Таблица платежей")

add_heading2("5.3 Добавление и изменение полей")
add_paragraph(
    "Кнопка «Поля…» открывает меню из трёх действий: добавить, переименовать и "
    "удалить поле. Для добавления задаются имя и тип данных; имя проверяется на "
    "допустимые символы и уникальность. Переименование использует ALTER TABLE "
    "RENAME COLUMN, удаление — DROP COLUMN с подтверждением. На рисунке 5.4 "
    "показан диалог добавления поля, на рисунке 5.5 — форма редактирования записи.")
add_figure("11_add_field.png", 11.0, "Рисунок 5.4 — Добавление поля")
add_figure("12_edit_record.png", 15.5, "Рисунок 5.5 — Редактирование записи")

add_heading2("5.4 Сохранённые запросы ЛР5–ЛР6")
add_paragraph(
    "Каталог содержит 12 запросов из предыдущих лабораторных работ и 3 "
    "дополнительных. SQL-поле доступно только для чтения, что исключает ввод "
    "произвольного запроса. При выборе запроса он выполняется автоматически; "
    "результат отображается в ListView, количество строк и время выполнения — в "
    "панели состояния. Перечень запросов приведён ниже.")
add_numbered([
    "ЛР5. Выборка из одной таблицы — WHERE id >= 2, ORDER BY position.",
    "ЛР5. Внутреннее соединение двух таблиц — налогоплательщики и инспекции.",
    "ЛР5. Соединение трёх таблиц — декларации, плательщик, сотрудник.",
    "ЛР5. Внешнее левое соединение — все сотрудники и суммы деклараций.",
    "ЛР5. Внешнее правое соединение — все платежи и распределения.",
    "ЛР5. Соединение с уточняющим условием — BETWEEN и IN по декларациям.",
    "ЛР6. Подзапрос в WHERE (IN) — сотрудники с декларациями от 50 000.",
    "ЛР6. Скалярный подзапрос — платежи выше среднего.",
    "ЛР6. Агрегатные функции — COUNT, AVG, MIN, MAX по платежам.",
    "ЛР6. GROUP BY и HAVING — инспекции с суммой деклараций больше 60 000.",
    "ЛР6. Подзапрос в FROM — плательщики с платежами больше 10 000.",
    "ЛР6. UNION, INTERSECT, EXCEPT — операции над множествами.",
    "Дополнительно. Сводный расчёт — начислено, оплачено, долг, остаток.",
    "Дополнительно. Нераспределённые платежи — платежи с остатком.",
    "Дополнительно. Нагрузка по инспекциям — количество и собираемость.",
])
add_paragraph(
    "На рисунках 5.6–5.9 показаны результаты запросов ЛР5 и ЛР6. Запросы 1–12 "
    "полностью совпадают с запросами из отчётов по лабораторным работам №5 и №6; "
    "изменён только способ их вызова — через сохранённый каталог.")
add_figure("04_query_l5_left.png", 16.0, "Рисунок 5.6 — LEFT JOIN: сотрудники и декларации")
add_figure("05_query_l5_right.png", 16.0, "Рисунок 5.7 — RIGHT JOIN: платежи и распределения")
add_figure("06_query_l6_group.png", 16.0, "Рисунок 5.8 — GROUP BY и HAVING")
add_figure("08_query_l6_setops.png", 16.0, "Рисунок 5.9 — UNION, INTERSECT, EXCEPT")

add_heading2("5.5 Экспорт в Excel")
add_paragraph(
    "Любая таблица и любой результат запроса экспортируются в .xlsx. Экспорт "
    "учитывает текущий поиск таблицы и текущий набор строк запроса. Генератор "
    "создаёт книгу с заголовком, закреплённой строкой, автофильтром, числовыми "
    "форматами, границами и шириной столбцов. Числовые значения записываются как "
    "числа, даты и телефоны — как текст, чтобы не потерять ведущие символы. "
    "На рисунке 5.10 показана открытая в LibreOffice книга таблицы, на рисунке "
    "5.11 — результат запроса.")
add_figure("13_excel_table.png", 15.0, "Рисунок 5.10 — Экспорт таблицы в .xlsx")
add_figure("14_excel_query.png", 14.0, "Рисунок 5.11 — Экспорт результата запроса в .xlsx")
add_paragraph(
    "Файл формируется без внешних библиотек: OOXML-части упаковываются в ZIP "
    "методом stored, для каждой части вычисляется CRC32. Такой файл открывается "
    "Microsoft Excel, LibreOffice Calc и другими редакторами.")

add_heading2("5.6 Бизнес-логика налогового контроля")
add_paragraph(
    "Раздел «Налоговый контроль» рассчитывает по каждому плательщику начислено, "
    "оплачено, распределено, задолженность и нераспределённый остаток. На рисунке "
    "5.12 показана сводка: у ООО «Луч» задолженность 16 000, у ООО «Горизонт» — "
    "3 400, у ИП Смирнова В.В. — 750; при этом платёж Смирнова на 750 остался "
    "нераспределённым.")
add_figure("09_business.png", 16.0, "Рисунок 5.12 — Сводка налогового контроля")
add_paragraph(
    "Диалог регистрации платежа (рисунок 5.13) проверяет налогоплательщика, дату, "
    "положительную сумму и код валюты. В одной транзакции создаётся платёж, затем "
    "сумма распределяется по непогашенным начислениям в порядке даты начисления. "
    "Для каждого начисления создаётся строка payment_distributions с налогом и "
    "КБК, а по декларациям агрегируется зачёт в payment_declarations. Если сумма "
    "платежа больше долга, остаток сохраняется как нераспределённый.")
add_figure("10_payment_dialog.png", 12.0, "Рисунок 5.13 — Регистрация платежа")
add_paragraph(
    "Второй операцией является начисление налога. Пользователь выбирает декларацию "
    "и вид налога; ставки заданы в приложении: налог на прибыль — 18 %, НДС — 20 %, "
    "УСН — 6 %. Сумма рассчитывается как total_amount × ставка / 100 с округлением "
    "до копеек. Повторное начисление того же налога по декларации запрещено. "
    "Начисление также выполняется в транзакции. Диалог начисления показан на "
    "рисунке 5.14.")
add_figure("15_assessment_dialog.png", 12.0, "Рисунок 5.14 — Начисление налога")
add_paragraph(
    "Все денежные величины форматируются с разделителями разрядов и двумя знаками "
    "после запятой. Округление выполняется на уровне бизнес-логики, а не только "
    "при отображении, что важно для корректного распределения платежей.")

add_heading2("5.7 Обработка ошибок и самопроверка")
add_paragraph(
    "Ошибки PostgreSQL показываются пользователю с текстом сервера. Например, при "
    "удалении инспекции, на которую ссылаются сотрудники, приложение выводит "
    "сообщение о нарушении внешнего ключа и откатывает транзакцию. Ошибки "
    "подключения сопровождаются диалогом настройки. Для проверки реализован режим "
    "--self-test, который выполняет 36 проверок и формирует отчёт selftest.txt.")

# ---------------------------------------------------------------------------
# 6 Руководство пользователя
# ---------------------------------------------------------------------------

add_heading1("6 Руководство пользователя")
add_heading2("6.1 Системные требования")
add_bullet("Windows 10/11 x64 или Windows Server с поддержкой Win32 GUI;")
add_bullet("PostgreSQL 14–17 (проверено на PostgreSQL 16);")
add_bullet("один самодостаточный файл TaxAdmin.exe — DLL рядом не требуются;")
add_bullet("разрешение экрана не менее 1280×720.")
add_heading2("6.2 Подготовка базы данных")
add_paragraph(
    "Если используется демонстрационный локальный сервер, выполните db/start.sh "
    "(Linux) или примените db/schema.sql и db/seed.sql к своей базе. По умолчанию "
    "приложение ожидает базу tax_administration на 127.0.0.1:55433 с пользователем "
    "tax_admin и паролем tax_admin.")
add_heading2("6.3 Запуск и подключение")
add_numbered([
    "Запустите TaxAdmin.exe. При первом запуске откроется диалог подключения.",
    "Укажите хост, порт, имя базы, пользователя и пароль. Кнопка «Проверить подключение» выполняет тестовый запрос.",
    "Нажмите «Подключиться». Параметры сохранятся в taxadmin.ini рядом с программой.",
    "Для смены базы используйте «Файл → Подключение…»; для повторного чтения данных — F5."
])
add_heading2("6.4 Работа с таблицами")
add_numbered([
    "Выберите таблицу в разделе «ТАБЛИЦЫ».",
    "Для поиска начните вводить текст в поле «Поиск» — фильтрация выполняется по всем столбцам.",
    "Двойной щелчок по строке открывает редактирование. Измените значения и нажмите «Сохранить».",
    "Кнопка «+ Добавить запись» создаёт новую строку. Поля, отмеченные звёздочкой, обязательны.",
    "Для NULL установите флажок NULL у необязательного поля.",
    "Кнопка «Удалить» удаляет выбранные строки после подтверждения.",
    "Кнопка «Поля…» позволяет добавить, переименовать или удалить столбец.",
    "Кнопка «Экспорт .xlsx» сохраняет видимые строки в книгу Excel."
])
add_heading2("6.5 Работа с запросами")
add_numbered([
    "Раскройте «ЗАПРОСЫ ЛР5» или «ЗАПРОСЫ ЛР6».",
    "Выберите запрос — он выполнится автоматически.",
    "SQL-поле предназначено только для просмотра; изменить текст запроса нельзя.",
    "Кнопка «Выполнить» повторяет запрос, «Экспорт .xlsx» сохраняет результат.",
    "Дополнительные запросы находятся в разделе «ДОПОЛНИТЕЛЬНО»."
])
add_heading2("6.6 Бизнес-операции")
add_numbered([
    "Откройте «БИЗНЕС-ЛОГИКА → Налоговый контроль».",
    "Изучите карточки начислено, оплачено, задолженность и нераспределённый остаток.",
    "Нажмите «Зарегистрировать платёж…», выберите плательщика, дату и сумму.",
    "После сохранения платёж автоматически распределится по непогашенным начислениям; появится сообщение с суммой распределения и остатком.",
    "Для расчёта налога нажмите «Начислить налог…», выберите декларацию и вид налога; сумма рассчитается по ставке.",
    "Кнопка «Обновить» перечитывает сводку."
])
add_heading2("6.7 Завершение работы")
add_paragraph(
    "Закройте главное окно или выберите «Файл → Выход». Соединение с PostgreSQL "
    "закрывается, несохранённые изменения в формах не применяются. Данные, "
    "сохранённые кнопкой «Сохранить», уже зафиксированы в базе.")

add_heading2("6.8 Сборка и развёртывание")
add_paragraph(
    "Проект собирается CMake. Кросс-сборка из Linux выполняется командой "
    "./build_win.sh; runtime MinGW линкуется статически, DLL PostgreSQL "
    "упаковываются в ресурсы, и в dist/ остаётся один TaxAdmin.exe. На Windows "
    "можно использовать MinGW-w64 (cmake -G \"MinGW Makefiles\") или Visual "
    "Studio (cmake -A x64). Готовый архив release/TaxAdmin-win64.zip содержит "
    "только TaxAdmin.exe, схему, seed-данные, taxadmin.example.ini и README. "
    "Для запуска достаточно распаковать архив, при необходимости настроить "
    "taxadmin.ini и запустить TaxAdmin.exe.")
add_paragraph(
    "На Linux-системе разработки приложение запускается скриптом ./run_wine.sh: "
    "он находит 64-битный Wine (при необходимости через nix-shell -p wine64), "
    "поднимает локальный PostgreSQL и запускает dist/TaxAdmin.exe. Для "
    "автоматической проверки используется ./run_wine.sh --self-test=selftest.txt.")

# ---------------------------------------------------------------------------
# 7 Тестирование
# ---------------------------------------------------------------------------

add_heading1("7 Тестирование")
add_paragraph(
    "Для автоматической проверки используется режим --self-test. Приложение "
    "подключается к базе, проверяет схему и данные, выполняет все 15 запросов, "
    "проводит CRUD-операции и ALTER TABLE с последующим откатом, проверяет "
    "бизнес-логику и создаёт .xlsx. Результат сохраняется в selftest.txt.")
add_paragraph(
    "Команда запуска (Windows): TaxAdmin.exe --self-test=selftest.txt. "
    "В Linux-окружении разработки приложение запускалось через Wine 11 x64. "
    "Итог последнего запуска: 36 проверок успешно, 0 ошибок. Основные группы "
    "проверок приведены ниже.")
add_bullet("Подключение и схема — 8 таблиц, демонстрационные данные: успешно.")
add_bullet("Сохранённые запросы — 15 запросов, непустые результаты: успешно.")
add_bullet("Просмотр таблиц — метаданные и первичный ключ: успешно.")
add_bullet("CRUD и ALTER TABLE — вставка, изменение, удаление, add/rename/drop поля: успешно.")
add_bullet("Бизнес-логика — сводка, платёж, распределение, начисление: успешно.")
add_bullet("Экспорт XLSX — создание и размер файла: успешно.")
add_paragraph(
    "Дополнительно вручную проверены: редактирование записи через форму и "
    "сохранение в PostgreSQL; фильтрация таблицы; открытие экспортированных книг "
    "в LibreOffice Calc; переключение запросов ЛР5/ЛР6; отображение NULL в "
    "результатах; ошибка внешнего ключа при удалении связанной записи. "
    "Полный протокол самопроверки приведён в приложении В.")

# ---------------------------------------------------------------------------
# 8 Выводы
# ---------------------------------------------------------------------------

add_heading1("8 Выводы")
add_paragraph(
    "В ходе выполнения лабораторных работ №7–8 разработано Windows-приложение "
    "Tax Administration на C++ с использованием Win32 API и PostgreSQL. "
    "Реализованы просмотр, поиск, добавление, редактирование и удаление записей, "
    "а также добавление, переименование и удаление полей. Все 12 запросов "
    "лабораторных работ №5–№6 сохранены в каталоге и доступны через интерфейс "
    "без возможности ввода произвольного SQL; добавлены 3 аналитических запроса.")
add_paragraph(
    "Реализована содержательная бизнес-логика: расчёт задолженности, регистрация "
    "платежа с автоматическим распределением по начислениям в транзакции, "
    "формирование связей платёж–декларация и начисление налогов по ставкам. "
    "Экспорт таблиц и результатов запросов в .xlsx реализован собственным "
    "генератором OOXML/ZIP, что позволило обойтись без сторонних библиотек.")
add_paragraph(
    "Приложение проверено автоматической самопроверкой (36 проверок, 0 ошибок), "
    "а также ручными сценариями. Подготовлены руководство пользователя, "
    "ER-диаграмма, схема архитектуры и листинг кода. Поставленная цель достигнута, "
    "задачи выполнены в полном объёме.")

# ---------------------------------------------------------------------------
# Источники
# ---------------------------------------------------------------------------

add_heading1("Список использованных источников")
for text in [
    "PostgreSQL Documentation. PostgreSQL 16. URL: https://www.postgresql.org/docs/16/.",
    "libpq — C library. PostgreSQL Documentation. URL: https://www.postgresql.org/docs/16/libpq.html.",
    "Microsoft Learn. Windows API reference. URL: https://learn.microsoft.com/windows/win32/.",
    "Microsoft Learn. Common Controls: List View, Tree View. URL: https://learn.microsoft.com/windows/win32/controls/.",
    "ECMA-376. Office Open XML — Part 1: Fundamentals and Markup Language Reference.",
    "cppreference.com. C++17 reference. URL: https://en.cppreference.com/.",
]:
    add_bullet(text)

# ---------------------------------------------------------------------------
# Приложение А. SQL-запросы
# ---------------------------------------------------------------------------

add_heading1("Приложение А. Сохранённые SQL-запросы")
add_paragraph(
    "Ниже приведены SQL-тексты, сохранённые в каталоге приложения. Запросы "
    "1–12 перенесены из ЛР5–ЛР6 без изменения; 13–15 добавлены для анализа "
    "задолженности, нераспределённых платежей и нагрузки по инспекциям.")

catalog_text = (ROOT / "src" / "catalog.cpp").read_text(encoding="utf-8")
sql_blocks = re.findall(r'R"\((.*?)\)"', catalog_text, flags=re.S)
query_titles = [
    "3.2. Выборка из одной таблицы",
    "3.3. Внутреннее соединение двух таблиц",
    "3.4. Соединение трёх таблиц",
    "3.5. Внешнее левое соединение",
    "3.6. Внешнее правое соединение",
    "3.7. Соединение с уточняющим условием",
    "3.2. Подзапрос в WHERE (IN)",
    "3.3. Скалярный подзапрос",
    "3.4. Агрегатные функции",
    "3.5. GROUP BY и HAVING",
    "3.6. Подзапрос в FROM",
    "3.7. UNION, INTERSECT, EXCEPT",
    "Сводный расчёт по налогоплательщикам",
    "Платежи с нераспределённым остатком",
    "Нагрузка и собираемость по инспекциям",
]
if len(sql_blocks) < 15:
    raise RuntimeError(f"Найдено только {len(sql_blocks)} SQL-блоков")
for index, title in enumerate(query_titles):
    add_paragraph(f"А.{index + 1}. {title}", size=14, bold=True, indent=True,
                  before=6, after=2, keep_next=True)
    add_code(sql_blocks[index].strip())

# ---------------------------------------------------------------------------
# Приложение Б. Листинг кода
# ---------------------------------------------------------------------------

add_heading1("Приложение Б. Листинг кода")
add_paragraph(
    "Ниже приведён полный исходный код приложения. Для компактности листинг "
    "набран в две колонки шрифтом Liberation Mono 7 пт; исходные файлы "
    "находятся в каталоге src проекта.")

code_section = doc.add_section(WD_SECTION.CONTINUOUS)
code_section.different_first_page_header_footer = False
code_section.header.is_linked_to_previous = True
code_section.footer.is_linked_to_previous = True
set_columns(code_section, 2, 300)

code_files = [
    "src/main.cpp",
    "src/app.h", "src/app.cpp",
    "src/util.h", "src/util.cpp",
    "src/db.h", "src/db.cpp",
    "src/catalog.h", "src/catalog.cpp",
    "src/business.h", "src/business.cpp",
    "src/xlsx.h", "src/xlsx.cpp",
    "src/ui.h", "src/ui.cpp",
    "src/dialogs.h", "src/dialogs.cpp",
    "src/pages.h", "src/pages.cpp",
    "src/selftest.h", "src/selftest.cpp",
    "resources/resource.h", "resources/app.rc",
    "CMakeLists.txt", "build_win.sh", "run_wine.sh",
]
for index, relative in enumerate(code_files, start=1):
    path = ROOT / relative
    text = path.read_text(encoding="utf-8")
    paragraph = doc.add_paragraph()
    paragraph.paragraph_format.first_line_indent = Cm(0)
    paragraph.paragraph_format.space_before = Pt(6 if index > 1 else 0)
    paragraph.paragraph_format.space_after = Pt(1)
    paragraph.paragraph_format.keep_with_next = True
    run = paragraph.add_run(f"Б.{index}. {relative}")
    set_run_font(run, size=8, bold=True)
    add_code_lines(text, size=6.6)

# ---------------------------------------------------------------------------
# Приложение В. Протокол самопроверки
# ---------------------------------------------------------------------------

back_section = doc.add_section(WD_SECTION.NEW_PAGE)
back_section.different_first_page_header_footer = False
back_section.header.is_linked_to_previous = True
back_section.footer.is_linked_to_previous = True
set_columns(back_section, 1)
add_heading1("Приложение В. Протокол самопроверки", page_break=False)
add_paragraph(
    "Ниже приведён файл selftest.txt, сформированный приложением при последнем "
    "запуске самопроверки.")
selftest_path = REPORT / "selftest.txt"
if not selftest_path.exists():
    raise FileNotFoundError(selftest_path)
add_code(selftest_path.read_text(encoding="utf-8"), size=8)

doc.save(OUT_DOCX)
print(f"Отчёт сохранён: {OUT_DOCX}")
