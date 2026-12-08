#pragma once

#include <QString>

namespace Imagine::Theme {

inline QString studioStylesheet() {
    return QStringLiteral(R"QSS(
        QMainWindow, QDialog, QWidget {
            background-color: #f8fafc;
            color: #0f172a;
            font-family: "Segoe UI", "Inter", sans-serif;
            font-size: 13px;
        }
        QFrame#TopBar {
            background-color: #ffffff;
            border-bottom: 1px solid #e2e8f0;
        }
        QFrame#PromptBarFrame {
            background-color: #ffffff;
            border: 2px solid #0f2942;
            border-radius: 10px;
        }
        QFrame#BottomBar {
            background-color: #ffffff;
            border-top: 1px solid #e2e8f0;
        }
        QGroupBox {
            background-color: #ffffff;
            border: 1px solid #cbd5e1;
            border-radius: 8px;
            margin-top: 10px;
            padding: 12px 10px 10px 10px;
            font-weight: 600;
            color: #0f2942;
        }
        QGroupBox::title {
            subcontrol-origin: margin;
            left: 10px;
            padding: 0 6px;
            color: #1d4ed8;
        }
        QPushButton {
            background-color: #ffffff;
            color: #0f172a;
            border: 1px solid #cbd5e1;
            border-radius: 8px;
            padding: 6px 12px;
            font-weight: 600;
        }
        QPushButton:hover {
            background-color: #f1f5f9;
            border-color: #94a3b8;
        }
        QPushButton:pressed {
            background-color: #e2e8f0;
        }
        QPushButton:disabled {
            background-color: #f1f5f9;
            color: #94a3b8;
            border-color: #e2e8f0;
        }
        QPushButton#GoBtn {
            background-color: #1d72f3;
            border: none;
            border-top-right-radius: 8px;
            border-bottom-right-radius: 8px;
            border-top-left-radius: 0px;
            border-bottom-left-radius: 0px;
            color: #ffffff;
            font-weight: 800;
            font-size: 14px;
            padding: 0 22px;
        }
        QPushButton#GoBtn:hover {
            background-color: #155ed0;
        }
        QPushButton#PrimaryBtn {
            background-color: #1d72f3;
            border: 1px solid #1d72f3;
            color: #ffffff;
            font-weight: 700;
            padding: 7px 14px;
        }
        QPushButton#PrimaryBtn:hover {
            background-color: #155ed0;
        }
        QPushButton#DarkBtn {
            background-color: #27272a;
            border: 1px solid #18181b;
            color: #ffffff;
            font-weight: 700;
            padding: 7px 14px;
        }
        QPushButton#DarkBtn:hover {
            background-color: #3f3f46;
        }
        QPushButton#DangerBtn {
            background-color: #dc2626;
            border: 1px solid #b91c1c;
            color: #ffffff;
            font-weight: 700;
        }
        QPushButton#PillBtn {
            background-color: #f1f5f9;
            border: 1px solid #cbd5e1;
            border-radius: 8px;
            padding: 5px 12px;
            color: #334155;
            font-weight: 600;
        }
        QPushButton#PillBtn:checked {
            background-color: #0f2942;
            border-color: #0f2942;
            color: #ffffff;
        }
        QPushButton#CharChip {
            background-color: #eff6ff;
            border: 1px solid #93c5fd;
            border-radius: 13px;
            padding: 3px 10px;
            font-size: 12px;
            color: #1e40af;
        }
        QPushButton#CharChip:checked {
            background-color: #1d72f3;
            border-color: #1d4ed8;
            color: #ffffff;
        }
        QComboBox#TopSelect {
            background-color: #ffffff;
            border: 2px solid #0f2942;
            border-radius: 10px;
            padding: 6px 12px;
            font-weight: 700;
            color: #0f172a;
        }
        QLineEdit#PromptInput {
            background-color: #ffffff;
            border: none;
            padding: 8px 12px;
            font-size: 14px;
            color: #0f172a;
        }
        QLineEdit, QTextEdit, QPlainTextEdit, QSpinBox, QDoubleSpinBox, QComboBox {
            background-color: #ffffff;
            border: 1px solid #cbd5e1;
            border-radius: 6px;
            padding: 5px 8px;
            color: #0f172a;
            selection-background-color: #1d72f3;
            selection-color: #ffffff;
        }
        QLineEdit:focus, QTextEdit:focus, QPlainTextEdit:focus, QComboBox:focus, QSpinBox:focus {
            border-color: #1d72f3;
        }
        QListWidget, QTableWidget {
            background-color: #ffffff;
            border: 1px solid #cbd5e1;
            border-radius: 8px;
            outline: none;
        }
        QListWidget::item:selected, QTableWidget::item:selected {
            background-color: #dbeafe;
            color: #1e3a8a;
        }
        QProgressBar {
            background-color: #e2e8f0;
            border: none;
            border-radius: 5px;
            text-align: center;
            color: #0f172a;
            height: 16px;
        }
        QProgressBar::chunk {
            background-color: #1d72f3;
            border-radius: 5px;
        }
        QSlider::groove:vertical {
            background: #e2e8f0;
            width: 6px;
            border-radius: 3px;
        }
        QSlider::handle:vertical {
            background: #ffffff;
            border: 2px solid #475569;
            height: 14px;
            width: 14px;
            margin: 0 -5px;
            border-radius: 8px;
        }
        QSlider::sub-page:vertical {
            background: #e2e8f0;
            border-radius: 3px;
        }
        QSlider::add-page:vertical {
            background: #334155;
            border-radius: 3px;
        }
    )QSS");
}

} // namespace Imagine::Theme
