

#include "raylib.h"

#include <algorithm>
#include <cmath>
#include <cctype>
#include <iomanip>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

namespace {

const char* ExpressionError = nullptr;

struct CalculatorParser {
    const std::string& expression;
    size_t position = 0;

    explicit CalculatorParser(const std::string& text) : expression(text) {}

    void SkipSpaces() {
        while (position < expression.size() && std::isspace(static_cast<unsigned char>(expression[position]))) ++position;
    }

    double Parse() {
        double result = ParseExpression();
        SkipSpaces();
        if (position != expression.size()) throw std::runtime_error("صيغة غير صالحة");
        return result;
    }

    double ParseExpression() {
        double value = ParseTerm();
        while (true) {
            SkipSpaces();
            if (position < expression.size() && expression[position] == '+') {
                ++position;
                value += ParseTerm();
            } else if (position < expression.size() && expression[position] == '-') {
                ++position;
                value -= ParseTerm();
            } else return value;
        }
    }

    double ParseTerm() {
        double value = ParsePower();
        while (true) {
            SkipSpaces();
            if (position < expression.size() && expression[position] == '*') {
                ++position;
                value *= ParsePower();
            } else if (position < expression.size() && expression[position] == '/') {
                ++position;
                double divisor = ParsePower();
                if (divisor == 0.0) throw std::runtime_error("لا يمكن القسمة على صفر");
                value /= divisor;
            } else if (position < expression.size() && expression[position] == '%') {
                ++position;
                double divisor = ParsePower();
                if (divisor == 0.0) throw std::runtime_error("لا يمكن القسمة على صفر");
                value = std::fmod(value, divisor);
            } else return value;
        }
    }

    double ParsePower() {
        double value = ParseUnary();
        SkipSpaces();
        if (position < expression.size() && expression[position] == '^') {
            ++position;
            double exponent = ParseUnary();
            value = std::pow(value, exponent);
        }
        return value;
    }

    double ParseUnary() {
        SkipSpaces();
        if (position < expression.size() && expression[position] == '+') {
            ++position;
            return ParseUnary();
        }
        if (position < expression.size() && expression[position] == '-') {
            ++position;
            return -ParseUnary();
        }
        return ParsePrimary();
    }

    double ParsePrimary() {
        SkipSpaces();
        if (position >= expression.size()) throw std::runtime_error("أكمل العملية");

        if (expression[position] == '(') {
            ++position;
            double value = ParseExpression();
            SkipSpaces();
            if (position >= expression.size() || expression[position] != ')')
                throw std::runtime_error("أقواس غير متوازنة");
            ++position;
            return value;
        }

        if (std::isalpha(static_cast<unsigned char>(expression[position]))) {
            size_t start = position;
            while (position < expression.size() && std::isalpha(static_cast<unsigned char>(expression[position]))) ++position;
            std::string name = expression.substr(start, position - start);
            std::transform(name.begin(), name.end(), name.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });

            if (name == "pi") return M_PI;
            if (name == "e") return std::exp(1.0);

            SkipSpaces();
            if (position >= expression.size() || expression[position] != '(')
                throw std::runtime_error("دالة غير معروفة");
            ++position;
            double argument = ParseExpression();
            SkipSpaces();
            if (position >= expression.size() || expression[position] != ')')
                throw std::runtime_error("أقواس غير متوازنة");
            ++position;

            if (name == "sin") return std::sin(argument);
            if (name == "cos") return std::cos(argument);
            if (name == "tan") return std::tan(argument);
            if (name == "asin") return std::asin(argument);
            if (name == "acos") return std::acos(argument);
            if (name == "atan") return std::atan(argument);
            if (name == "sqrt") {
                if (argument < 0) throw std::runtime_error("الجذر لعدد سالب غير معرف");
                return std::sqrt(argument);
            }
            if (name == "ln") {
                if (argument <= 0) throw std::runtime_error("اللوغاريتم الطبيعي يتطلب عدداً موجباً");
                return std::log(argument);
            }
            if (name == "log") {
                if (argument <= 0) throw std::runtime_error("اللوغاريتم يتطلب عدداً موجباً");
                return std::log10(argument);
            }
            if (name == "abs") return std::fabs(argument);
            if (name == "exp") return std::exp(argument);
            throw std::runtime_error("دالة غير معروفة: " + name);
        }

        size_t start = position;
        while (position < expression.size() &&
               (std::isdigit(static_cast<unsigned char>(expression[position])) || expression[position] == '.')) ++position;
        if (start == position) throw std::runtime_error("رقم غير صحيح");

        try {
            size_t consumed = 0;
            double value = std::stod(expression.substr(start, position - start), &consumed);
            if (consumed == 0) throw std::runtime_error("رقم غير صحيح");
            return value;
        } catch (...) {
            throw std::runtime_error("رقم غير صحيح");
        }
    }
};

std::string FormatNumber(double value) {
    if (!std::isfinite(value)) throw std::runtime_error("النتيجة غير صالحة");
    if (value == 0.0) return "0";
    std::ostringstream stream;
    stream << std::setprecision(12);
    if (std::fabs(value) >= 1e10 || std::fabs(value) < 1e-7)
        stream << std::scientific;
    stream << value;
    std::string result = stream.str();
    return result;
}

double Evaluate(const std::string& expression) {
    return CalculatorParser(expression).Parse();
}

bool IsInside(Rectangle bounds, Vector2 point) {
    return CheckCollisionPointRec(point, bounds);
}

void DrawButton(Rectangle bounds, const char* label, Color color) {
    Vector2 mouse = GetMousePosition();
    bool hovered = IsInside(bounds, mouse);
    DrawRectangleRounded(bounds, 0.14f, 8, hovered ? Color{62, 74, 94, 255} : color);
    DrawRectangleRoundedLines(bounds, 0.14f, 8, hovered ? Color{112, 145, 196, 255} : Color{48, 58, 74, 255});
    int fontSize = 19;
    int textWidth = MeasureText(label, fontSize);
    DrawText(label, static_cast<int>(bounds.x + (bounds.width - textWidth) / 2),
             static_cast<int>(bounds.y + (bounds.height - fontSize) / 2), fontSize, RAYWHITE);
}

void RemoveLast(std::string& text) {
    if (text.empty()) return;
    text.pop_back();
    while (!text.empty() && (static_cast<unsigned char>(text.back()) & 0xC0) == 0x80) text.pop_back();
}

std::string NormalizeExpression(std::string expression) {
    const std::string multiplySymbol = "\u00D7";
    const std::string divideSymbol = "\u00F7";

    size_t position = 0;
    while ((position = expression.find(multiplySymbol, position)) != std::string::npos) {
        expression.replace(position, multiplySymbol.size(), "*");
        position += 1;
    }

    position = 0;
    while ((position = expression.find(divideSymbol, position)) != std::string::npos) {
        expression.replace(position, divideSymbol.size(), "/");
        position += 1;
    }
    return expression;
}

struct EquationSolution {
    double root1 = 0.0;
    double root2 = 0.0;
    bool hasTwoRoots = false;
};

EquationSolution SolveEquation(const std::string& input) {
    std::string expression = NormalizeExpression(input);
    size_t equals = expression.find('=');
    if (equals == std::string::npos) throw std::runtime_error("أدخل معادلة تحتوي على علامة =");

    std::string left = expression.substr(0, equals);
    std::string right = expression.substr(equals + 1);

    auto replaceX = [](std::string value, double x) {
        std::ostringstream number;
        number << '(' << std::setprecision(15) << x << ')';
        size_t position = 0;
        while ((position = value.find('x', position)) != std::string::npos) {
            value.replace(position, 1, number.str());
            position += number.str().size();
        }
        return value;
    };

    auto equationValue = [&](double x) {
        return Evaluate(replaceX(left, x)) - Evaluate(replaceX(right, x));
    };

    std::vector<double> roots;
    double previousX = -100.0;
    double previousY = equationValue(previousX);

    for (double x = -99.75; x <= 100.0; x += 0.25) {
        double currentY = equationValue(x);
        if (std::fabs(previousY) < 1e-8) {
            bool found = false;
            for (double root : roots) if (std::fabs(root - previousX) < 1e-5) found = true;
            if (!found) roots.push_back(previousX);
        }
        if (previousY * currentY < 0.0) {
            double a = previousX;
            double b = x;
            for (int i = 0; i < 80; ++i) {
                double middle = (a + b) / 2.0;
                if (equationValue(a) * equationValue(middle) <= 0.0) b = middle;
                else a = middle;
            }
            double root = (a + b) / 2.0;
            bool found = false;
            for (double existing : roots) if (std::fabs(existing - root) < 1e-5) found = true;
            if (!found) roots.push_back(root);
        }
        previousX = x;
        previousY = currentY;
    }

    if (roots.empty()) throw std::runtime_error("لا يوجد حل حقيقي في المدى -100 إلى 100");
    EquationSolution solution;
    solution.root1 = roots[0];
    if (roots.size() > 1) {
        solution.root2 = roots[1];
        solution.hasTwoRoots = true;
    }
    return solution;
}

} // namespace

int main() {
    SetConfigFlags(FLAG_WINDOW_RESIZABLE | FLAG_MSAA_4X_HINT);
    InitWindow(800, 620, "آلة حاسبة متقدمة");
    SetWindowMinSize(720, 620);
    SetTargetFPS(60);

    std::string expression;
    std::string result = "0";
    std::string errorMessage;
    std::vector<std::string> history;

    const std::vector<std::string> keys = {
        "7", "8", "9", "/", "sqrt(",
        "4", "5", "6", "*", "^",
        "1", "2", "3", "-", "(",
        "0", ".", "%", "+", ")",
        "sin(", "cos(", "tan(", "ln(", "pi",
        "log(", "abs(", "exp(", "e", "x",
        "=", "C"
    };

    while (!WindowShouldClose()) {
        const int screenWidth = GetScreenWidth();
        const int screenHeight = GetScreenHeight();
        const float startX = 40.0f;
        const float startY = 145.0f;
        const float buttonWidth = 72.0f;
        const float buttonHeight = 48.0f;
        const float gap = 8.0f;
        const Rectangle inputBox{startX, 58, 720, 62};
        const Vector2 mouse = GetMousePosition();

        if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
            for (size_t i = 0; i < keys.size(); ++i) {
                const int row = static_cast<int>(i / 5);
                const int column = static_cast<int>(i % 5);
                Rectangle button{
                    startX + column * (buttonWidth + gap),
                    startY + row * (buttonHeight + gap),
                    buttonWidth, buttonHeight
                };
                if (IsInside(button, mouse)) {
                    const std::string& key = keys[i];
                    if (key == "C") {
                        expression.clear();
                        result = "0";
                        errorMessage.clear();
                    } else {
                        expression += key;
                    }
                }
            }
        }

        if (IsKeyPressed(KEY_BACKSPACE)) RemoveLast(expression);
        if (IsKeyPressed(KEY_ESCAPE)) {
            expression.clear();
            result = "0";
            errorMessage.clear();
        }

        int codepoint = GetCharPressed();
        while (codepoint > 0) {
            if (codepoint >= 32 && codepoint != 127 && expression.size() < 180) {
                int encodedSize = 0;
                const char* encoded = CodepointToUTF8(codepoint, &encodedSize);
                if (encodedSize > 0) expression.append(encoded, encodedSize);
            }
            codepoint = GetCharPressed();
        }

        auto calculate = [&]() {
            if (expression.empty()) return;
            try {
                if (expression.find('=') != std::string::npos) {
                    EquationSolution solution = SolveEquation(expression);
                    result = solution.hasTwoRoots
                        ? "x1 = " + FormatNumber(solution.root1) + ", x2 = " + FormatNumber(solution.root2)
                        : "x = " + FormatNumber(solution.root1);
                } else {
                    result = FormatNumber(Evaluate(expression));
                }
                errorMessage.clear();
                history.insert(history.begin(), expression + " = " + result);
                if (history.size() > 8) history.pop_back();
            } catch (const std::exception& e) {
                errorMessage = e.what();
                result = "خطأ";
            }
        };

        if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER)) calculate();

        const Rectangle equalsButton{
            startX + 4 * (buttonWidth + gap),
            startY + 6 * (buttonHeight + gap),
            buttonWidth, buttonHeight
        };
        const Rectangle backspaceButton{
            startX + 3 * (buttonWidth + gap),
            startY + 6 * (buttonHeight + gap),
            buttonWidth, buttonHeight
        };

        if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
            if (IsInside(equalsButton, mouse)) calculate();
            if (IsInside(backspaceButton, mouse)) RemoveLast(expression);
        }

        BeginDrawing();
        ClearBackground(Color{18, 24, 32, 255});
        DrawRectangle(0, 0, screenWidth, 6, Color{89, 161, 133, 255});
        DrawText("SCIENTIFIC CALCULATOR", 40, 20, 18, Color{145, 170, 191, 255});

        DrawRectangleRounded(inputBox, 0.10f, 8, Color{31, 40, 52, 255});
        DrawRectangleRoundedLines(inputBox, 0.10f, 8, Color{89, 161, 133, 255});
        DrawText(expression.empty() ? "0" : expression.c_str(), 58, 68, 24, RAYWHITE);

        if (!errorMessage.empty()) {
            DrawText(errorMessage.c_str(), 40, 125, 15, Color{255, 120, 120, 255});
        } else {
            const std::string resultLabel = "= " + result;
            int resultWidth = MeasureText(resultLabel.c_str(), 28);
            DrawText(resultLabel.c_str(), std::max(400, screenWidth - 760), 98, 28,
                     Color{120, 220, 170, 255});
        }

        for (size_t i = 0; i < keys.size(); ++i) {
            const int row = static_cast<int>(i / 5);
            const int column = static_cast<int>(i % 5);
            Rectangle button{
                startX + column * (buttonWidth + gap),
                startY + row * (buttonHeight + gap),
                buttonWidth, buttonHeight
            };
            const bool operatorKey = keys[i].find_first_of("*/+-^()%") != std::string::npos;
            const bool functionKey = keys[i].find("(") != std::string::npos;
            Color buttonColor = operatorKey ? Color{70, 92, 124, 255} :
                                functionKey ? Color{72, 82, 114, 255} :
                                Color{48, 59, 74, 255};
            if (keys[i] == "C") buttonColor = Color{139, 67, 67, 255};
            DrawButton(button, keys[i].c_str(), buttonColor);
        }

        DrawButton(equalsButton, "=", Color{47, 125, 95, 255});
        DrawButton(backspaceButton, "Back", Color{112, 78, 78, 255});

        DrawText("HISTORY", 560, 145, 14, Color{145, 170, 191, 255});
        for (size_t i = 0; i < history.size(); ++i) {
            DrawText(history[i].c_str(), 560, 170 + static_cast<int>(i * 18), 13,
                     i == 0 ? Color{120, 220, 170, 255} : Color{175, 187, 198, 255});
        }

        DrawText("Enter = calculate    Backspace = delete    Esc = clear", 40, screenHeight - 28, 14,
                 Color{145, 170, 191, 255});
        EndDrawing();
    }

    CloseWindow();
    return 0;
}
