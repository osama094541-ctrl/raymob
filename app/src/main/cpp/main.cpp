#include "raymob.h"
#include "llama.h"
#include <string>
#include <vector>
#include <sstream>
#include <cstdio>
#include <fstream>
#include <cstring>
#include <cstdint>
#include <sys/stat.h>

struct ChatMessage {
    std::string text;
    bool isUser;
};

llama_model* model = nullptr;
llama_context* ctx = nullptr;
std::string debugInfo = "";

std::string GetAndroidInternalDir() {
    std::ifstream cmdline("/proc/self/cmdline");
    std::string pkgName;
    if (std::getline(cmdline, pkgName, '\0') && !pkgName.empty()) {
        return "/data/data/" + pkgName + "/files";
    }
    return "/data/data/com.raylib.raymob/files";
}

std::string GetApkPath() {
    std::ifstream maps("/proc/self/maps");
    std::string line;
    while (std::getline(maps, line)) {
        size_t pos = line.find("/data/app/");
        if (pos != std::string::npos && line.find(".apk") != std::string::npos) {
            size_t endPos = line.find(".apk", pos) + 4;
            return line.substr(pos, endPos - pos);
        }
    }
    return "NOT_FOUND";
}

std::string ExtractModelFromAssets(const char* assetName) {
    std::string internalPath = GetAndroidInternalDir();
    mkdir(internalPath.c_str(), 0777);
    std::string destPath = internalPath + "/" + assetName;

    if (FileExists(destPath.c_str()) && GetFileLength(destPath.c_str()) > 10000000) {
        return destPath;
    }

    std::string apkPath = GetApkPath();
    debugInfo = "APK: " + apkPath;
    if (apkPath == "NOT_FOUND") return destPath;

    FILE* apk = fopen(apkPath.c_str(), "rb");
    if (!apk) {
        debugInfo += " | Cannot open APK";
        return destPath;
    }

    std::string targetEntry = std::string("assets/") + assetName;
    uint32_t sig = 0;

    while (fread(&sig, 4, 1, apk) == 1) {
        if (sig == 0x04034b50) {
            uint8_t header[26];
            if (fread(header, 1, 26, apk) != 26) break;

            uint16_t compression = *(uint16_t*)(header + 4);
            uint32_t compSize    = *(uint32_t*)(header + 14);
            uint16_t nameLen     = *(uint16_t*)(header + 22);
            uint16_t extraLen    = *(uint16_t*)(header + 24);

            std::string entryName(nameLen, '\0');
            if (fread(&entryName[0], 1, nameLen, apk) != nameLen) break;
            fseek(apk, extraLen, SEEK_CUR);

            if (entryName == targetEntry) {
                debugInfo += " | Found! comp=" + std::to_string(compression) + " size=" + std::to_string(compSize);
                if (compression == 0 && compSize > 0) {
                    FILE* out = fopen(destPath.c_str(), "wb");
                    if (out) {
                        char buf[65536];
                        uint32_t remaining = compSize;
                        while (remaining > 0) {
                            size_t toRead = remaining < sizeof(buf) ? remaining : sizeof(buf);
                            size_t r = fread(buf, 1, toRead, apk);
                            if (r == 0) break;
                            fwrite(buf, 1, r, out);
                            remaining -= r;
                        }
                        fclose(out);
                    }
                }
                break;
            } else {
                fseek(apk, compSize, SEEK_CUR);
            }
        } else {
            break;
        }
    }

    fclose(apk);
    return destPath;
}

bool InitLocalAI(const std::string& modelPath) {
    llama_backend_init();

    llama_model_params model_params = llama_model_default_params();
    model = llama_model_load_from_file(modelPath.c_str(), model_params);
    if (!model) return false;

    llama_context_params ctx_params = llama_context_default_params();
    ctx_params.n_ctx = 512;
    ctx_params.n_threads = 4;
    ctx = llama_init_from_model(model, ctx_params);
    
    return (ctx != nullptr);
}

std::string AskPhoneAI(const std::string& userPrompt) {
    if (!ctx || !model) return "Model not loaded!";

    std::string formattedPrompt = "<|im_start|>system\nAnswer briefly in 1 or 2 short sentences.<|im_end|>\n<|im_start|>user\n" 
                                  + userPrompt + "<|im_end|>\n<|im_start|>assistant\n";

    const llama_vocab* vocab = llama_model_get_vocab(model);

    std::vector<llama_token> tokens(formattedPrompt.length() + 16);
    int n_tokens = llama_tokenize(vocab, formattedPrompt.c_str(), formattedPrompt.length(), tokens.data(), tokens.size(), true, true);
    if (n_tokens < 0) return "Tokenize error!";
    tokens.resize(n_tokens);

    llama_batch batch = llama_batch_get_one(tokens.data(), tokens.size());
    if (llama_decode(ctx, batch) != 0) return "Decode error!";

    llama_sampler* smpl = llama_sampler_chain_init(llama_sampler_chain_default_params());
    llama_sampler_chain_add(smpl, llama_sampler_init_greedy());

    std::string response = "";
    int max_tokens = 50;

    for (int i = 0; i < max_tokens; i++) {
        llama_token new_token_id = llama_sampler_sample(smpl, ctx, -1);

        if (llama_vocab_is_eog(vocab, new_token_id)) break;

        char buf[128];
        int n = llama_token_to_piece(vocab, new_token_id, buf, sizeof(buf), 0, true);
        if (n > 0) response.append(buf, n);

        batch = llama_batch_get_one(&new_token_id, 1);
        if (llama_decode(ctx, batch) != 0) break;
    }

    llama_sampler_free(smpl);
    llama_memory_clear(llama_get_memory(ctx), true);
    return response.empty() ? "..." : response;
}

std::string WrapText(const std::string& text, int maxChars) {
    std::string result, line, word;
    std::istringstream words(text);
    while (words >> word) {
        if (line.length() + word.length() + 1 > (size_t)maxChars) {
            result += line + "\n";
            line = word;
        } else {
            if (!line.empty()) line += " ";
            line += word;
        }
    }
    result += line;
    return result;
}

int main() {
    InitWindow(0, 0, "AI Chat");
    SetTargetFPS(60);

    std::string modelPath = ExtractModelFromAssets("SmolLM2-135M-Instruct-Q4_K_L.gguf");
    bool aiReady = InitLocalAI(modelPath);

    std::vector<ChatMessage> messages;
    if (aiReady) {
        messages.push_back({ "Hello! How can I help you today?", false });
    } else {
        messages.push_back({ WrapText("Size: " + std::to_string(GetFileLength(modelPath.c_str())) + " | " + debugInfo, 26), false });
    }

    std::string currentInput = "";
    int fontSize = 36;
    bool keyboardOpen = false;

    while (!WindowShouldClose()) {
        int screenW = GetScreenWidth();
        int screenH = GetScreenHeight();

        Vector2 touchPos = GetMousePosition();
        bool tapped = IsMouseButtonPressed(MOUSE_BUTTON_LEFT);

        int barOffsetY = keyboardOpen ? (screenH / 2) : 150;
        Rectangle inputBox = { 20, (float)(screenH - barOffsetY + 20), (float)(screenW - 190), 100 };
        Rectangle sendBtn  = { (float)(screenW - 150), (float)(screenH - barOffsetY + 20), 130, 100 };

        if (tapped && CheckCollisionPointRec(touchPos, inputBox)) {
            ShowSoftKeyboard();
            keyboardOpen = true;
        } else if (tapped && !CheckCollisionPointRec(touchPos, sendBtn) && keyboardOpen) {
            HideSoftKeyboard();
            keyboardOpen = false;
        }

        int key = GetCharPressed();
        while (key > 0) {
            if (key >= 32 && key <= 125) {
                currentInput += (char)key;
            }
            key = GetCharPressed();
        }
        if (IsKeyPressed(KEY_BACKSPACE) && !currentInput.empty()) {
            currentInput.pop_back();
        }

        bool sendTriggered = (tapped && CheckCollisionPointRec(touchPos, sendBtn)) || IsKeyPressed(KEY_ENTER);
        if (sendTriggered && !currentInput.empty() && aiReady) {
            HideSoftKeyboard();
            keyboardOpen = false;
            
            int charsPerLine = (screenW - 200) / 20;
            if (charsPerLine < 20) charsPerLine = 20;

            messages.push_back({ WrapText(currentInput, charsPerLine), true });
            
            std::string reply = AskPhoneAI(currentInput);
            messages.push_back({ WrapText(reply, charsPerLine), false });

            currentInput = "";
            
            if (messages.size() > 5) {
                messages.erase(messages.begin(), messages.begin() + (messages.size() - 5));
            }
        }

        BeginDrawing();
        ClearBackground(Color{ 245, 246, 250, 255 });

        DrawRectangle(0, 0, screenW, 120, Color{ 45, 52, 54, 255 });
        DrawText("My Offline AI", 35, 42, 42, WHITE);

        int currentY = 150;
        for (const auto& msg : messages) {
            int lineCount = 1;
            for (char c : msg.text) if (c == '\n') lineCount++;
            int bubbleH = (lineCount * (fontSize + 8)) + 30;
            int bubbleW = screenW - 140;

            if (msg.isUser) {
                Rectangle userBubble = { (float)(screenW - bubbleW - 25), (float)currentY, (float)bubbleW, (float)bubbleH };
                DrawRectangleRounded(userBubble, 0.2f, 10, Color{ 9, 132, 227, 255 });
                DrawText(msg.text.c_str(), (int)userBubble.x + 25, currentY + 18, fontSize, WHITE);
            } else {
                Rectangle aiBubble = { 25, (float)currentY, (float)bubbleW, (float)bubbleH };
                DrawRectangleRounded(aiBubble, 0.2f, 10, WHITE);
                DrawRectangleRoundedLines(aiBubble, 0.2f, 10, LIGHTGRAY);
                DrawText(msg.text.c_str(), 50, currentY + 18, fontSize, DARKGRAY);
            }

            currentY += bubbleH + 25;
        }

        DrawRectangle(0, screenH - barOffsetY, screenW, 150, WHITE);
        DrawLine(0, screenH - barOffsetY, screenW, screenH - barOffsetY, LIGHTGRAY);

        DrawRectangleRounded(inputBox, 0.25f, 10, Color{ 240, 240, 240, 255 });
        if (currentInput.empty()) {
            DrawText("Tap here to type...", (int)inputBox.x + 25, (int)inputBox.y + 32, 32, GRAY);
        } else {
            int maxInputChars = (int)(inputBox.width - 50) / 18;
            std::string displayStr = currentInput.length() > (size_t)maxInputChars ? currentInput.substr(currentInput.length() - maxInputChars) : currentInput;
            DrawText((displayStr + "|").c_str(), (int)inputBox.x + 25, (int)inputBox.y + 32, 32, BLACK);
        }
DrawRectangleRounded(sendBtn, 0.25f, 10, Color{ 9, 132, 227, 255 });
DrawText("Send", (int)sendBtn.x + 22, (int)sendBtn.y + 32, 34, WHITE);
EndDrawing();
}
if (ctx) llama_free(ctx);
if (model) llama_model_free(model);
llama_backend_free();
CloseWindow();
return 0;
}
