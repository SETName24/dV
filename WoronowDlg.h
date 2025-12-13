#pragma once

#include <QApplication>
#include <QDialog>
#include <QVBoxLayout>
#include <QFormLayout>
#include <QLineEdit>
#include <QSpinBox>
#include <QPushButton>
#include <QLabel>
#include <QIntValidator>

class WoronowDlg : public QDialog {
    Q_OBJECT
public:
    WoronowDlg(QWidget* parent = nullptr) ;

    int getThickness() const { return thicknessEdit->text().toInt(); }
    int getVertices() const { return verticesEdit->text().toInt(); }
    int getHeight() const { return heightEdit->text().toInt(); }

private slots:
    void onCreateClicked() {
        // ћожно добавить проверку или обработку значений здесь
        accept();  // «акрывает диалог с кодом QDialog::Accepted
    }

private:
    QLineEdit* thicknessEdit;
    QLineEdit* verticesEdit;
    QLineEdit* heightEdit;
};