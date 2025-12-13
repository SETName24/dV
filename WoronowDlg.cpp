#include "stdafx.h"
#include "WoronowDlg.h"

WoronowDlg::WoronowDlg(QWidget* parent) : QDialog(parent)
{
    setWindowTitle(QStringLiteral("Создать Диаграмму Вороного"));
    setModal(true);
    setFixedSize(300, 250);

    QVBoxLayout* mainLayout = new QVBoxLayout(this);

    QLabel* titleLabel = new QLabel(QStringLiteral("Параметры объекта"));
    titleLabel->setAlignment(Qt::AlignCenter);
    titleLabel->setStyleSheet("font-weight: bold; font-size: 16px;");
    mainLayout->addWidget(titleLabel);

    QFormLayout* formLayout = new QFormLayout();

    // Поле Толщина
    thicknessEdit = new QLineEdit();
    thicknessEdit->setValidator(new QIntValidator(1, 1000, this));
    formLayout->addRow(QStringLiteral("Толщина:"), thicknessEdit);

    // Поле Высота
    heightEdit = new QLineEdit();
    heightEdit->setValidator(new QIntValidator(1, 1000, this));
    formLayout->addRow(QStringLiteral("Высота:"), heightEdit);

    // Поле Кол-во вершин
    verticesEdit = new QLineEdit();
    verticesEdit->setValidator(new QIntValidator(3, 1000, this));
    formLayout->addRow(QStringLiteral("Кол-во вершин:"), verticesEdit);

    mainLayout->addLayout(formLayout);

    // Кнопка Создать
    QPushButton* createButton = new QPushButton(QStringLiteral("Создать"));
    createButton->setStyleSheet(
        "QPushButton {"
        "  background-color: #4CAF50; color: white; padding: 8px; border-radius: 5px;"
        "} "
        "QPushButton:hover { background-color: #45a049; }"
    );
    mainLayout->addWidget(createButton, 0, Qt::AlignCenter);

    connect(createButton, &QPushButton::clicked, this, &WoronowDlg::onCreateClicked);
}
