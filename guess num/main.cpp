#include <iostream>
#include <cstdlib>
#include <ctime>
#include <fstream>
#include <string>
#include <vector>
#include <algorithm>
#include <graphics.h>
#include <conio.h>
#include <windows.h>
#include <mmsystem.h>
#pragma comment(lib, "winmm.lib")
#include <sstream>
#include <iomanip>
#include <cmath>

using namespace std;
// 窗口尺寸记忆函数声明
void saveWindowSize(int w, int h);
void loadWindowSize(int& w, int& h);

// 管理员密码（用于查看答案）
const string PASSWORD = "1234";
// 分数保存文件
const string SCORE_FILE = "scores\\Game.dat";

// 辅助：std::string 按 UTF-8 转 wstring（仅用于英语/数字动态内容）
wstring stringToWString(const string& str) {
    int len = MultiByteToWideChar(CP_UTF8, 0, str.c_str(), -1, NULL, 0);
    wchar_t* wstr = new wchar_t[len];
    MultiByteToWideChar(CP_UTF8, 0, str.c_str(), -1, wstr, len);
    wstring result(wstr);
    delete[] wstr;
    return result;
}

// 辅助：坐标是否在矩形内
bool inRect(int x, int y, const RECT& r) {
    return x >= r.left && x <= r.right && y >= r.top && y <= r.bottom;
}

class GuessGame {
private:
    int secret[4];      // 计算机生成的 4 位不重复数字
    int score;          // 当前分数
    bool showAnswer;    // 是否显示答案
    int attempts;       // 已猜次数
    vector<int> input;  // 当前输入的 4 位（点击或键盘）
    RECT slots[4];      // 输入槽位置
    vector<pair<int, RECT>> keypad; // 数字键盘按钮
    RECT btnSubmit, btnHelp, btnReveal, btnReset, btnBack;
    RECT btnLeaderboard;
    int winW = 800, winH = 600;       // 窗口尺寸（带记忆）
    const int minW = 800, minH = 600; // 最小尺寸限制
    bool pwdOverlay = false;
    bool pwdVisible = false;
    string pwdBuf;
    RECT pwdPanel{}, pwdInput{}, pwdToggle{}, pwdOk{}, pwdCancel{};
    wstring pwdError;
    // 答案文本
    wstring answerCache;
    bool lbOverlay = false;
    RECT lbPanel{}, lbClose{}, lbBack{};
    struct LeaderEntry {
        string name = "";
        string time = "";
        int attempts = 0;
        int score = 0;
        int timeUsedSec = 0;
        string region = "";
        string ageGroup = "";
        string job = "";
    };
    vector<LeaderEntry> leaderboard;
    bool lbDataLoaded = false;
    int lbFilterType = 0;
    RECT btnLbAll{}, btnLbDay{}, btnLbWeek{}, btnLbMonth{};
    // 胜利后自动展示的排行榜与当前局记录
    bool winOverlay = false;
    RECT winPanel{}, btnExitGame{}, btnPlayAgain{};
    LeaderEntry lastRecord{};
    time_t gameStart{};

public:
    GuessGame() {
        score = 1000;   // 初始分 1000
        attempts = 0;
        showAnswer = false;
        generateSecret();
    }

    // 生成 4 位不重复随机数（首位允许 0）
    void generateSecret() {
        srand((unsigned int)time(0));
        bool used[10] = { false };
        for (int i = 0; i < 4; i++) {
            int num;
            do { num = rand() % 10; } while (used[num]);
            secret[i] = num;
            used[num] = true;
        }
    }

    // 校验 4 位不重复数字
    bool isValidGuess(const string& guess) {
        if (guess.length() != 4) return false;
        bool used[10] = { false };
        for (int i = 0; i < 4; i++) {
            if (!isdigit(guess[i])) return false;
            int num = guess[i] - '0';
            if (used[num]) return false;
            used[num] = true;
        }
        return true;
    }

    // 计算 (x, y) 并按规则计分：错一次 -100，答对 +20
    pair<int, int> checkGuess(const string& guess) {
        int x = 0, y = 0;
        for (int i = 0; i < 4; i++) {
            int g = guess[i] - '0';
            if (g == secret[i]) {
                x++;
            }
            else {
                for (int j = 0; j < 4; j++) {
                    if (g == secret[j]) { y++; break; }
                }
            }
        }
        attempts++;
        if (x == 4) {
            score += 20; // 猜对一次奖励 20 分
        }
        else {
            score -= 100; // 每猜错一次扣 100 分
        }
        return make_pair(x, y);
    }

    // 帮助：针对当前输入给出每一位的提示
    wstring getDetailedHelp(const string& guess) {
        wstring help = L"详细提示:\n";
        for (int i = 0; i < 4; i++) {
            int g = guess[i] - '0';
            if (g == secret[i]) {
                help += L"第" + to_wstring(i + 1) + L"位数字和位置均正确\n";
            }
            else {
                bool found = false;
                for (int j = 0; j < 4; j++) {
                    if (g == secret[j]) { found = true; break; }
                }
                if (found) help += L"第" + to_wstring(i + 1) + L"位数字正确但位置不对\n";
                else help += L"第" + to_wstring(i + 1) + L"位数字不存在\n";
            }
        }
        return help;
    }

    // 查看答案：图形界面下输入密码
    bool viewAnswer() {
        pwdOverlay = true; pwdVisible = false; pwdBuf.clear(); pwdError = L"";
        renderPwdOverlay();
        return true;
    }

    // 保存分数到文件（追加）
    void saveScore() {
        // 确保目录存在（简单创建失败也不影响写入相对路径）
        CreateDirectoryW(L"scores", NULL);
        ofstream file(SCORE_FILE, ios::app);
        if (file.is_open()) {
            time_t now = time(0);
            tm t{}; localtime_s(&t, &now);
            char buf[32]; strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M:%S", &t);
            file << "时间: " << buf << " 次数: " << attempts << " 分数: " << score << "\n";
            file.close();
        }
    }

    // 在面板上展示结果与分数
    void showResult(int x, int y) {
        setfillcolor(BLACK); solidrectangle(40, 200, 360, 290);
        settextcolor(x == 4 ? YELLOW : LIGHTGRAY);
        wstring result = (x == 4) ? L"正确!" : L"继续加油";
        outtextxy(50, 210, result.c_str());
        settextcolor(LIGHTBLUE);
        wstring match = L"提示 (x,y): (" + to_wstring(x) + L", " + to_wstring(y) + L")";
        outtextxy(50, 235, match.c_str());
        settextcolor(LIGHTGREEN);
        wstring scoreStr = L"当前分数: " + to_wstring(score) + L"  已猜: " + to_wstring(attempts);
        outtextxy(50, 260, scoreStr.c_str());
    }

    // 绘制静态 UI
    void drawStaticUI() {
        winW = getwidth();
        winH = getheight();
        setbkcolor(BLACK); cleardevice();
        // 标题与规则区域
        settextcolor(LIGHTRED); settextstyle(max(24, winW / 30), 0, _T("黑体"));
        outtextxy(winW / 2 - 80, 20, L"猜数游戏");
        settextcolor(WHITE); settextstyle(14, 0, _T("黑体"));
        outtextxy(20, 60, L"规则: 输入4位不重复数字, (x,y) 显示匹配情况");
        outtextxy(20, 80, L"每猜错 -100 分; 猜对 +20 分; H 帮助; C 查看答案");

        // 自适应布局参数
        int margin = 20;
        int rightW = max(140, winW / 5);
        int slotH = 50;
        int slotW = max(70, (winW - rightW - margin * 2 - 3 * 20) / 4);
        int slotY = 110;
        // 四个输入槽居左排布
        for (int i = 0; i < 4; i++) {
            int x0 = margin + i * (slotW + 20);
            slots[i] = { x0, slotY, x0 + slotW, slotY + slotH };
        }
        setlinecolor(WHITE);
        for (int i = 0; i < 4; i++) rectangle(slots[i].left, slots[i].top, slots[i].right, slots[i].bottom);

        // 数字键盘 0-9 贴近底部左侧
        keypad.clear();
        int w = max(45, winW / 20), h = max(35, winH / 18), gap = 10;
        int baseX = margin, baseY = winH - (h * 4 + gap * 3) - margin;
        int num = 1;
        for (int r = 0; r < 3; r++) {
            for (int c = 0; c < 3; c++) {
                RECT rc{ baseX + c * (w + gap), baseY + r * (h + gap), baseX + c * (w + gap) + w, baseY + r * (h + gap) + h };
                keypad.push_back({ num, rc }); num++;
            }
        }
        RECT rc0{ baseX + 1 * (w + gap), baseY + 3 * (h + gap), baseX + 1 * (w + gap) + w, baseY + 3 * (h + gap) + h };
        keypad.push_back({ 0, rc0 });
        for (auto& k : keypad) { rectangle(k.second.left, k.second.top, k.second.right, k.second.bottom); outtextxy(k.second.left + w / 2 - 6, k.second.top + h / 2 - 8, stringToWString(to_string(k.first)).c_str()); }

        // 控制按钮在右侧垂直排列
        int panelX = winW - rightW - margin;
        btnSubmit = { panelX, slotY, panelX + rightW, slotY + 50 };
        btnHelp = { panelX, slotY + 60, panelX + rightW, slotY + 95 };
        btnReveal = { panelX, slotY + 105, panelX + rightW, slotY + 140 };
        btnReset = { panelX, slotY + 150, panelX + rightW, slotY + 185 };
        btnBack = { panelX, slotY + 195, panelX + rightW, slotY + 230 };
        btnLeaderboard = { panelX, slotY + 240, panelX + rightW, slotY + 275 };
        rectangle(btnSubmit.left, btnSubmit.top, btnSubmit.right, btnSubmit.bottom); outtextxy(btnSubmit.left + 10, btnSubmit.top + 15, L"提交");
        rectangle(btnHelp.left, btnHelp.top, btnHelp.right, btnHelp.bottom);     outtextxy(btnHelp.left + 10, btnHelp.top + 10, L"帮助(H)");
        rectangle(btnReveal.left, btnReveal.top, btnReveal.right, btnReveal.bottom); outtextxy(btnReveal.left + 10, btnReveal.top + 10, L"查看(C)");
        rectangle(btnReset.left, btnReset.top, btnReset.right, btnReset.bottom); outtextxy(btnReset.left + 10, btnReset.top + 10, L"重置");
        rectangle(btnBack.left, btnBack.top, btnBack.right, btnBack.bottom);     outtextxy(btnBack.left + 10, btnBack.top + 10, L"退格");
        rectangle(btnLeaderboard.left, btnLeaderboard.top, btnLeaderboard.right, btnLeaderboard.bottom); outtextxy(btnLeaderboard.left + 10, btnLeaderboard.top + 10, L"排行榜");

        // 右下角尺寸调整手柄视觉提示
        setlinecolor(DARKGRAY);
        int gx = winW - 18, gy = winH - 18;
        for (int i = 0; i < 3; i++) line(gx - i * 6, winH - 2, winW - 2, gy - i * 6);

        // 密码面板布局
        int panelW = max(360, winW / 2), panelH = 160;
        int px = winW / 2 - panelW / 2, py = winH / 2 - panelH / 2;
        pwdPanel = { px, py, px + panelW, py + panelH };
        pwdInput = { px + 20, py + 60, px + panelW - 120, py + 100 };
        pwdToggle = { pwdInput.right + 10, py + 60, pwdInput.right + 50, py + 100 };
        pwdOk = { px + panelW - 90, py + 120, px + panelW - 20, py + 150 };
        pwdCancel = { px + 20, py + 120, px + 90, py + 150 };

        // 若允许查看答案，在信息区展示答案
        if (showAnswer && !answerCache.empty()) {
            settextcolor(YELLOW);
            outtextxy(40, 180, answerCache.c_str());
        }
    }

    // 渲染当前输入到槽位
    void renderInput() {
        setfillcolor(BLACK);
        for (int i = 0; i < 4; i++) solidrectangle(slots[i].left + 1, slots[i].top + 1, slots[i].right - 1, slots[i].bottom - 1);
        settextcolor(LIGHTCYAN); settextstyle(24, 0, _T("黑体"));
        for (int i = 0; i < (int)input.size(); i++) {
            outtextxy(slots[i].left + 18, slots[i].top + 15, stringToWString(to_string(input[i])).c_str());
        }
    }

    // 渲染密码输入框
    void renderPwdOverlay() {
        setfillcolor(RGB(0, 0, 0)); solidrectangle(0, 0, winW, winH);
        setfillcolor(RGB(30, 30, 30)); solidrectangle(pwdPanel.left, pwdPanel.top, pwdPanel.right, pwdPanel.bottom);
        setlinecolor(WHITE); rectangle(pwdPanel.left, pwdPanel.top, pwdPanel.right, pwdPanel.bottom);
        settextcolor(WHITE); outtextxy(pwdPanel.left + 20, pwdPanel.top + 20, L"请输入密码");
        setlinecolor(WHITE); rectangle(pwdInput.left, pwdInput.top, pwdInput.right, pwdInput.bottom);
        rectangle(pwdToggle.left, pwdToggle.top, pwdToggle.right, pwdToggle.bottom); outtextxy(pwdToggle.left + 6, pwdToggle.top + 10, pwdVisible ? L"隐藏" : L"显示");
        rectangle(pwdOk.left, pwdOk.top, pwdOk.right, pwdOk.bottom); outtextxy(pwdOk.left + 10, pwdOk.top + 5, L"确定");
        rectangle(pwdCancel.left, pwdCancel.top, pwdCancel.right, pwdCancel.bottom); outtextxy(pwdCancel.left + 10, pwdCancel.top + 5, L"取消");
        settextcolor(LIGHTCYAN);
        if (pwdBuf.empty()) { outtextxy(pwdInput.left + 8, pwdInput.top + 8, L"请输入密码"); }
        else {
            wstring s;
            if (pwdVisible) { for (char c : pwdBuf) s += wchar_t(c); }
            else { for (size_t i = 0; i < pwdBuf.size(); ++i) s += L"*"; }
            outtextxy(pwdInput.left + 8, pwdInput.top + 8, s.c_str());
        }
        if (!pwdError.empty()) { settextcolor(LIGHTRED); outtextxy(pwdPanel.left + 20, pwdPanel.bottom - 30, pwdError.c_str()); }
    }

    void submitPwd() {
        if (pwdBuf == PASSWORD) {
            showAnswer = true;
            PlaySound(TEXT("SystemAsterisk"), NULL, SND_ALIAS | SND_ASYNC);
            // 生成答案文本缓存
            wostringstream os; os << L"正确答案: " << secret[0] << secret[1] << secret[2] << secret[3];
            answerCache = os.str();
            pwdOverlay = false; pwdError = L""; pwdBuf.clear();
            drawStaticUI(); renderInput();
        }
        else {
            PlaySound(TEXT("SystemExclamation"), NULL, SND_ALIAS | SND_ASYNC);
            pwdError = L"密码错误";
            renderPwdOverlay();
        }
    }

    string formatBeijingNow() {
        time_t now = time(0);
        tm utc{}; gmtime_s(&utc, &now);
        utc.tm_hour += 8;
        if (utc.tm_hour >= 24) { utc.tm_hour -= 24; utc.tm_mday += 1; }
        // 简单的月底跨越处理
        // 这里不精确处理闰年，足以用于记录展示
        char buf[32]; snprintf(buf, sizeof(buf), "%04d-%02d-%02d %02d:%02d:%02d",
            utc.tm_year + 1900, utc.tm_mon + 1, utc.tm_mday, utc.tm_hour, utc.tm_min, utc.tm_sec);
        return string(buf);
    }

    void loadLeaderboard() {
        leaderboard.clear();
        CreateDirectoryW(L"scores", NULL);
        ifstream f("scores\\leaderboard.txt");
        string line;
        while (getline(f, line)) {
            if (line.empty()) continue;
            // 兼容两种格式：name\ttime\tattempts,score[,timeUsed]
            string name, time; int attempts = 0, score = 0; int timeUsed = 999999;
            size_t p1 = line.find('\t'); if (p1 == string::npos) continue;
            size_t p2 = line.find('\t', p1 + 1); if (p2 == string::npos) continue;
            name = line.substr(0, p1);
            time = line.substr(p1 + 1, p2 - p1 - 1);
            string rest = line.substr(p2 + 1);
            // rest 可能是 "a,s" 或 "a,s,t"
            vector<string> parts; string cur; stringstream rs(rest);
            while (getline(rs, cur, ',')) parts.push_back(cur);
            if (parts.size() >= 2) { attempts = stoi(parts[0]); score = stoi(parts[1]); }
            if (parts.size() >= 3) { timeUsed = stoi(parts[2]); }
            leaderboard.push_back({ name, time, attempts, score, timeUsed });
        }
        f.close();
        sort(leaderboard.begin(), leaderboard.end(), [](const LeaderEntry& a, const LeaderEntry& b) {
            if (a.score != b.score) return a.score > b.score;
            return a.timeUsedSec < b.timeUsedSec;
            });
        if (leaderboard.size() > 100) leaderboard.resize(100);
    }

    void saveLeaderboard() {
        ofstream f("scores\\leaderboard.txt", ios::out | ios::trunc);
        for (auto& e : leaderboard) {
            f << e.name << '\t' << e.time << '\t' << e.attempts << ',' << e.score << ',' << e.timeUsedSec << "\n";
        }
        f.close();
    }

    void recordWin() {
        loadLeaderboard();
        int id = rand() % 10000;
        string name = string("玩家-") + to_string(id);
        string timeStr = formatBeijingNow();
        int timeUsed = (int)difftime(time(0), gameStart);
        LeaderEntry e{ name, timeStr, attempts, score, timeUsed };
        leaderboard.push_back(e);
        lastRecord = e;
        sort(leaderboard.begin(), leaderboard.end(), [](const LeaderEntry& a, const LeaderEntry& b) {
            if (a.score != b.score) return a.score > b.score;
            return a.timeUsedSec < b.timeUsedSec;
            });
        if (leaderboard.size() > 100) leaderboard.resize(100);
        saveLeaderboard();
    }

    void renderLeaderboardOverlay() {
        if (!lbDataLoaded) { loadLeaderboard(); lbDataLoaded = true; }
        lbOverlay = true;
        int margin = 24;
        int panelW = winW - margin * 2;
        int panelH = winH - margin * 2;
        int px = margin, py = margin;
        lbPanel = { px, py, px + panelW, py + panelH };

        // 背景与面板，先清屏避免元素重叠（绘制顺序即 z-index）
        setfillcolor(RGB(0, 0, 0)); solidrectangle(0, 0, winW, winH);
        setfillcolor(RGB(40, 40, 40)); solidrectangle(lbPanel.left, lbPanel.top, lbPanel.right, lbPanel.bottom);
        setlinecolor(WHITE); rectangle(lbPanel.left, lbPanel.top, lbPanel.right, lbPanel.bottom);
        setbkmode(TRANSPARENT);

        // 顶部栏与返回按钮
        setfillcolor(RGB(55, 55, 55)); solidrectangle(lbPanel.left, lbPanel.top, lbPanel.right, lbPanel.top + 86);
        lbBack = { lbPanel.left + 16, lbPanel.top + 10, lbPanel.left + 116, lbPanel.top + 50 };
        setfillcolor(RGB(90, 90, 90)); solidrectangle(lbBack.left, lbBack.top, lbBack.right, lbBack.bottom);
        setlinecolor(WHITE); rectangle(lbBack.left, lbBack.top, lbBack.right, lbBack.bottom);
        settextcolor(WHITE); outtextxy(lbBack.left + 22, lbBack.top + 10, L"返回");
        settextcolor(WHITE); outtextxy(lbPanel.left + 140, lbPanel.top + 16, L"排行榜");
        // 筛选按钮
        int bx = lbPanel.left + 140, by = lbPanel.top + 52; int bw = 90, bh = 28;
        btnLbAll = { bx, by, bx + bw, by + bh };
        btnLbDay = { bx + bw + 10, by, bx + 2 * bw + 10, by + bh };
        btnLbWeek = { bx + 2 * bw + 20, by, bx + 3 * bw + 20, by + bh };
        btnLbMonth = { bx + 3 * bw + 30, by, bx + 4 * bw + 30, by + bh };
        auto drawTab = [&](RECT r, const wchar_t* t, bool active) { setfillcolor(active ? RGB(80, 140, 220) : RGB(90, 90, 90)); solidrectangle(r.left, r.top, r.right, r.bottom); setlinecolor(WHITE); rectangle(r.left, r.top, r.right, r.bottom); settextcolor(WHITE); outtextxy(r.left + 10, r.top + 4, t); };
        drawTab(btnLbAll, L"总榜", lbFilterType == 0);
        drawTab(btnLbDay, L"日榜", lbFilterType == 1);
        drawTab(btnLbWeek, L"周榜", lbFilterType == 2);
        drawTab(btnLbMonth, L"月榜", lbFilterType == 3);

        // 表格区域与列宽计算
        int tableLeft = lbPanel.left + 16;
        int tableTop = lbPanel.top + 100;
        int tableRight = lbPanel.right - 16;
        int tableBottom = lbPanel.bottom - 60;
        setlinecolor(DARKGRAY); rectangle(tableLeft, tableTop, tableRight, tableBottom);
        int totalW = tableRight - tableLeft;
        int colRank = max(60, totalW * 8 / 100);
        int colName = max(140, totalW * 18 / 100);
        int colTime = max(220, totalW * 36 / 100);
        int colAtt = max(100, totalW * 12 / 100);
        int colScore = max(80, totalW * 10 / 100);
        int colUsed = totalW - (colRank + colName + colTime + colAtt + colScore);
        int x0 = tableLeft;
        int gx[6] = { x0,
            x0 += colRank,
            x0 += colName,
            x0 += colTime,
            x0 += colAtt,
            x0 += colScore };
        // 列分隔线
        setlinecolor(DARKGRAY);
        line(gx[1], tableTop, gx[1], tableBottom);
        line(gx[2], tableTop, gx[2], tableBottom);
        line(gx[3], tableTop, gx[3], tableBottom);
        line(gx[4], tableTop, gx[4], tableBottom);
        line(gx[5], tableTop, gx[5], tableBottom);

        // 表头
        int headH = 28; settextcolor(WHITE);
        outtextxy(gx[0] + 10, tableTop + 4, L"排名");
        outtextxy(gx[1] + 10, tableTop + 4, L"玩家");
        outtextxy(gx[2] + 10, tableTop + 4, L"时间(北京时间)");
        outtextxy(gx[3] + 10, tableTop + 4, L"次数");
        outtextxy(gx[4] + 10, tableTop + 4, L"得分");
        outtextxy(gx[5] + 10, tableTop + 4, L"用时(s)");
        line(tableLeft, tableTop + headH, tableRight, tableTop + headH);

        // 数据行（统一行高与对齐）
        int rowH = 28; int y = tableTop + headH + 4; settextcolor(LIGHTGRAY);
        auto filtered = leaderboard;
        filtered.erase(remove_if(filtered.begin(), filtered.end(), [&](const LeaderEntry& e) {
            if (lbFilterType == 0) return false;
            // 解析时间 YYYY-MM-DD HH:MM:SS
            int Y = 0, M = 0, D = 0, h = 0, m = 0, s = 0; sscanf_s(e.time.c_str(), "%d-%d-%d %d:%d:%d", &Y, &M, &D, &h, &m, &s);
            tm bj{}; bj.tm_year = Y - 1900; bj.tm_mon = M - 1; bj.tm_mday = D; bj.tm_hour = h; bj.tm_min = m; bj.tm_sec = s;
            time_t t = _mkgmtime(&bj) - 8 * 3600; // 转UTC
            tm now{}; time_t n = time(0); gmtime_s(&now, &n);
            // 转北京时间零点
            time_t nbj = n + 8 * 3600; tm nbjtm{}; gmtime_s(&nbjtm, &nbj); nbjtm.tm_hour = 0; nbjtm.tm_min = 0; nbjtm.tm_sec = 0; time_t dayStart = _mkgmtime(&nbjtm) - 8 * 3600;
            if (lbFilterType == 1) return t < dayStart; // 日榜
            if (lbFilterType == 2) return t < dayStart - 6 * 24 * 3600; // 周榜
            if (lbFilterType == 3) return t < dayStart - 29 * 24 * 3600; // 月榜
            return false;
            }), filtered.end());
        int maxRows = (tableBottom - y) / rowH;
        for (int i = 0; i < (int)filtered.size() && i < maxRows; ++i) {
            int cy = y + i * rowH;
            // 头像圆与首字母
            setfillcolor(RGB(120, 120, 180)); solidcircle(gx[1] + 12, cy + 10, 10);
            wstring initials = stringToWString(filtered[i].name.empty() ? string("P") : string(1, filtered[i].name[0]));
            outtextxy(gx[1] + 6, cy + 2, initials.c_str());
            outtextxy(gx[0] + 10, cy, stringToWString(to_string(i + 1)).c_str());
            outtextxy(gx[1] + 28, cy, stringToWString(filtered[i].name).c_str());
            outtextxy(gx[2] + 10, cy, stringToWString(filtered[i].time).c_str());
            outtextxy(gx[3] + 10, cy, stringToWString(to_string(filtered[i].attempts)).c_str());
            outtextxy(gx[4] + 10, cy, stringToWString(to_string(filtered[i].score)).c_str());
            outtextxy(gx[5] + 10, cy, stringToWString(to_string(filtered[i].timeUsedSec)).c_str());
        }

        // 底部退出按钮（触摸目标>=100x40）
        lbClose = { tableRight - 110, lbPanel.bottom - 50, tableRight - 10, lbPanel.bottom - 10 };
        setfillcolor(RGB(90, 90, 90)); solidrectangle(lbClose.left, lbClose.top, lbClose.right, lbClose.bottom);
        setlinecolor(WHITE); rectangle(lbClose.left, lbClose.top, lbClose.right, lbClose.bottom);
        settextcolor(WHITE); outtextxy(lbClose.left + 20, lbClose.top + 10, L"退出");
    }

    void renderWinOverlay() {
        winOverlay = true; lbOverlay = false; // 只显示一个覆盖层
        loadLeaderboard();
        int panelW = winW - 80, panelH = winH - 100;
        int px = 40, py = 50;
        winPanel = { px, py, px + panelW, py + panelH };
        // 背景与面板（先清屏再绘制，避免覆盖内容）
        setbkcolor(BLACK); cleardevice();
        setfillcolor(RGB(0, 0, 0)); solidrectangle(0, 0, winW, winH);
        setfillcolor(RGB(35, 35, 35)); solidrectangle(winPanel.left, winPanel.top, winPanel.right, winPanel.bottom);
        setlinecolor(LIGHTGRAY); rectangle(winPanel.left, winPanel.top, winPanel.right, winPanel.bottom);
        setbkmode(TRANSPARENT);
        // 标题
        settextcolor(WHITE); settextstyle(max(24, winW / 35), 0, _T("黑体"));
        outtextxy(winPanel.left + 20, winPanel.top + 15, L"本局成绩与排行榜");
        // 分隔线
        setlinecolor(DARKGRAY); line(winPanel.left + 16, winPanel.top + 46, winPanel.right - 16, winPanel.top + 46);
        // 左侧：本局详细记录
        int infoX = winPanel.left + 20; int infoY = winPanel.top + 50;
        settextcolor(WHITE); settextstyle(20, 0, _T("黑体"));
        outtextxy(infoX, infoY, L"本局记录");
        // 防缺失处理
        LeaderEntry rec = lastRecord;
        if (rec.name.empty()) rec.name = "玩家";
        if (rec.time.empty()) rec.time = formatBeijingNow();
        wstring wUser = L"玩家: " + stringToWString(rec.name);
        wstring wTime = L"时间(北京时间): " + stringToWString(rec.time);
        wstring wAtt = L"尝试次数: " + stringToWString(to_string(rec.attempts));
        wstring wUsed = L"用时(秒): " + stringToWString(to_string(max(0, rec.timeUsedSec)));
        wstring wScore = L"得分: " + stringToWString(to_string(rec.score));
        settextcolor(LIGHTCYAN);
        outtextxy(infoX, infoY + 30, wUser.c_str());
        outtextxy(infoX, infoY + 60, wTime.c_str());
        outtextxy(infoX, infoY + 90, wAtt.c_str());
        outtextxy(infoX, infoY + 120, wUsed.c_str());
        outtextxy(infoX, infoY + 150, wScore.c_str());
        // 准确率与图表
        int reward = 20; int penalty = max(0, (rec.attempts - 1) * 100);
        int total = reward + penalty;
        int accuracy = (int)llround((long double)reward / (long double)max(1, total) * 100.0L);
        settextcolor(WHITE);
        outtextxy(infoX, infoY + 180, (L"准确率: " + stringToWString(to_string(accuracy)) + L"%").c_str());
        // 柱状图：红为扣分，绿为奖励
        int chartX = infoX; int chartY = infoY + 220; int chartW = 320; int chartH = 100;
        setlinecolor(LIGHTGRAY); rectangle(chartX, chartY, chartX + chartW, chartY + chartH);
        int pW = total ? (chartW * penalty / total) : 0;
        int rW = chartW - pW;
        setfillcolor(RGB(220, 80, 80)); solidrectangle(chartX + 1, chartY + 1, chartX + pW, chartY + chartH - 1);
        setfillcolor(RGB(80, 200, 120)); solidrectangle(chartX + pW, chartY + 1, chartX + chartW - 1, chartY + chartH - 1);
        settextcolor(LIGHTCYAN); outtextxy(chartX + 10, chartY + chartH + 6, (L"扣分:" + stringToWString(to_string(penalty)) + L"  奖励:" + stringToWString(to_string(reward))).c_str());
        // 成就徽章
        wstring badge = L"C";
        if (rec.attempts == 1 && rec.score >= 1020) badge = L"S";
        else if (rec.attempts <= 2) badge = L"A";
        else if (rec.attempts <= 3) badge = L"B";
        setfillcolor(RGB(240, 200, 60)); solidcircle(infoX + 370, infoY + 100, 24);
        settextcolor(BLACK); settextstyle(28, 0, _T("Arial"));
        outtextxy(infoX + 362, infoY + 92, badge.c_str());
        settextcolor(WHITE); settextstyle(20, 0, _T("黑体"));
        outtextxy(infoX + 350, infoY + 130, L"徽章");
        // 差值与历史对比功能已移除
        // 右侧：排行榜表格
        int tableX = infoX + 400; int startY = winPanel.top + 50;
        settextcolor(WHITE); outtextxy(tableX, startY, L"排行榜(前100)");
        int rowH = 24;
        settextcolor(LIGHTCYAN);
        outtextxy(tableX, startY + 26, L"排名");
        outtextxy(tableX + 60, startY + 26, L"玩家");
        outtextxy(tableX + 180, startY + 26, L"时间");
        outtextxy(tableX + 360, startY + 26, L"次数");
        outtextxy(tableX + 430, startY + 26, L"得分");
        outtextxy(tableX + 500, startY + 26, L"用时(s)");
        int maxRows = (winPanel.bottom - (startY + 26) - 120) / rowH;
        if (leaderboard.empty()) {
            settextcolor(LIGHTRED);
            outtextxy(tableX, startY + 60, L"暂无历史成绩记录");
        }
        else {
            settextcolor(WHITE);
            for (int i = 0; i < (int)leaderboard.size() && i < maxRows; ++i) {
                int y = startY + 26 + (i + 1) * rowH;
                outtextxy(tableX, y, stringToWString(to_string(i + 1)).c_str());
                outtextxy(tableX + 60, y, stringToWString(leaderboard[i].name).c_str());
                outtextxy(tableX + 180, y, stringToWString(leaderboard[i].time).c_str());
                outtextxy(tableX + 360, y, stringToWString(to_string(leaderboard[i].attempts)).c_str());
                outtextxy(tableX + 430, y, stringToWString(to_string(leaderboard[i].score)).c_str());
                outtextxy(tableX + 500, y, stringToWString(to_string(leaderboard[i].timeUsedSec)).c_str());
            }
        }
        // 底部两个操作按钮（对比色，>=100x40）
        btnExitGame = { winPanel.left + 60, winPanel.bottom - 70, winPanel.left + 180, winPanel.bottom - 30 };
        btnPlayAgain = { winPanel.right - 180, winPanel.bottom - 70, winPanel.right - 60, winPanel.bottom - 30 };
        setfillcolor(RGB(210, 70, 70)); solidrectangle(btnExitGame.left, btnExitGame.top, btnExitGame.right, btnExitGame.bottom);
        setfillcolor(RGB(70, 180, 90)); solidrectangle(btnPlayAgain.left, btnPlayAgain.top, btnPlayAgain.right, btnPlayAgain.bottom);
        setlinecolor(WHITE); rectangle(btnExitGame.left, btnExitGame.top, btnExitGame.right, btnExitGame.bottom);
        rectangle(btnPlayAgain.left, btnPlayAgain.top, btnPlayAgain.right, btnPlayAgain.bottom);
        settextcolor(WHITE); settextstyle(20, 0, _T("黑体"));
        outtextxy(btnExitGame.left + 12, btnExitGame.top + 10, L"退出游戏");
        outtextxy(btnPlayAgain.left + 12, btnPlayAgain.top + 10, L"再来一次");
    }

    // 主循环：鼠标/键盘交互
    void run() {
        // 载入上次窗口尺寸
        loadWindowSize(winW, winH);
        if (winW < minW) winW = minW; if (winH < minH) winH = minH;
        initgraph(winW, winH);
        // 保证窗口可自由调整尺寸
        HWND hwnd = GetHWnd();
        LONG style = GetWindowLong(hwnd, GWL_STYLE);
        SetWindowLong(hwnd, GWL_STYLE, style | WS_THICKFRAME | WS_MINIMIZEBOX | WS_MAXIMIZEBOX | WS_SIZEBOX);
        drawStaticUI();
        input.clear(); renderInput();
        gameStart = time(0);

        bool gameOver = false;
        ExMessage msg;
        while (!gameOver) {
            if (peekmessage(&msg, EX_MOUSE | EX_KEY, true)) {
                if (msg.message == WM_KEYDOWN) {
                    if (pwdOverlay) {
                        if (msg.vkcode == VK_ESCAPE) { pwdOverlay = false; pwdBuf.clear(); pwdError = L""; drawStaticUI(); renderInput(); }
                        else if (msg.vkcode == VK_RETURN) { submitPwd(); }
                        else if (msg.vkcode == VK_BACK) { if (!pwdBuf.empty()) { pwdBuf.pop_back(); Beep(500, 40); renderPwdOverlay(); } }
                        else if (msg.vkcode >= '0' && msg.vkcode <= '9') { if (pwdBuf.size() < 8) { pwdBuf.push_back(char(msg.vkcode)); Beep(800, 40); renderPwdOverlay(); } }
                    }
                    else if (msg.vkcode == 'H') { // 帮助
                        if (input.size() == 4) {
                            string guess; for (int d : input) guess += char('0' + d);
                            wstring h = getDetailedHelp(guess);
                            MessageBox(NULL, h.c_str(), L"帮助", MB_OK);
                        }
                    }
                    else if (msg.vkcode == 'C') { // 查看答案
                        viewAnswer();
                    }
                    else if (msg.vkcode >= '0' && msg.vkcode <= '9') {
                        int d = msg.vkcode - '0';
                        if (input.size() < 4 && find(input.begin(), input.end(), d) == input.end()) {
                            input.push_back(d); Beep(900, 40); renderInput();
                        }
                    }
                    else if (msg.vkcode == VK_BACK) {
                        if (!input.empty()) { input.pop_back(); Beep(500, 40); renderInput(); }
                    }
                }
                else if (msg.message == WM_LBUTTONUP) {
                    int mx = msg.x, my = msg.y;
                    if (pwdOverlay) {
                        if (inRect(mx, my, pwdToggle)) { pwdVisible = !pwdVisible; renderPwdOverlay(); }
                        else if (inRect(mx, my, pwdOk)) { submitPwd(); }
                        else if (inRect(mx, my, pwdCancel)) { pwdOverlay = false; pwdBuf.clear(); pwdError = L""; drawStaticUI(); renderInput(); }
                        continue;
                    }
                    if (lbOverlay) {
                        if (inRect(mx, my, lbBack)) { lbOverlay = false; lbDataLoaded = false; drawStaticUI(); renderInput(); }
                        else if (inRect(mx, my, lbClose)) { lbOverlay = false; lbDataLoaded = false; drawStaticUI(); renderInput(); }
                        else if (inRect(mx, my, btnLbAll)) { lbFilterType = 0; renderLeaderboardOverlay(); }
                        else if (inRect(mx, my, btnLbDay)) { lbFilterType = 1; renderLeaderboardOverlay(); }
                        else if (inRect(mx, my, btnLbWeek)) { lbFilterType = 2; renderLeaderboardOverlay(); }
                        else if (inRect(mx, my, btnLbMonth)) { lbFilterType = 3; renderLeaderboardOverlay(); }
                        continue;
                    }
                    // 数字按钮
                    for (auto& k : keypad) {
                        if (inRect(mx, my, k.second)) {
                            int d = k.first;
                            if (input.size() < 4 && find(input.begin(), input.end(), d) == input.end()) {
                                input.push_back(d); PlaySound(TEXT("SystemDefault"), NULL, SND_ALIAS | SND_ASYNC); renderInput();
                            }
                        }
                    }
                    // 控制按钮
                    if (inRect(mx, my, btnBack)) { if (!input.empty()) { input.pop_back(); PlaySound(TEXT("SystemDefault"), NULL, SND_ALIAS | SND_ASYNC); renderInput(); } }
                    if (inRect(mx, my, btnReset)) { input.clear(); attempts = 0; score = 1000; generateSecret(); showAnswer = false; PlaySound(TEXT("SystemDefault"), NULL, SND_ALIAS | SND_ASYNC); renderInput(); setfillcolor(BLACK); solidrectangle(40, 200, 360, 290); }
                    if (inRect(mx, my, btnHelp)) { if (input.size() == 4) { string guess; for (int d : input) guess += char('0' + d); wstring h = getDetailedHelp(guess); MessageBox(NULL, h.c_str(), L"帮助", MB_OK); } }
                    if (inRect(mx, my, btnReveal)) { viewAnswer(); }
                    if (inRect(mx, my, btnSubmit)) {
                        if (input.size() == 4) {
                            string guess; for (int d : input) guess += char('0' + d);
                            auto res = checkGuess(guess);
                            showResult(res.first, res.second);
                            if (res.first == 4) {
                                PlaySound(TEXT("SystemAsterisk"), NULL, SND_ALIAS | SND_ASYNC);
                                recordWin(); saveScore();
                                renderWinOverlay();
                            }
                            else {
                                PlaySound(TEXT("SystemQuestion"), NULL, SND_ALIAS | SND_ASYNC);
                            }
                        }
                        else {
                            settextcolor(LIGHTRED); outtextxy(50, 180, L"需要输入4位且互不重复的数字");
                        }
                    }
                    if (inRect(mx, my, btnLeaderboard)) { renderLeaderboardOverlay(); }
                    if (winOverlay) {
                        if (inRect(mx, my, btnExitGame)) {
                            // 安全终止
                            HWND hwnd = GetHWnd();
                            RECT rc; GetClientRect(hwnd, &rc);
                            saveWindowSize(rc.right - rc.left, rc.bottom - rc.top);
                            closegraph();
                            ExitProcess(0);
                        }
                        else if (inRect(mx, my, btnPlayAgain)) {
                            // 重置状态，开始新局，保留排行榜
                            winOverlay = false;
                            attempts = 0; score = 1000; showAnswer = false; answerCache.clear(); input.clear();
                            generateSecret();
                            drawStaticUI(); renderInput();
                            gameStart = time(0);
                        }
                        continue;
                    }
                }
                else if (msg.message == WM_SIZE) {
                    // 获取新尺寸并强制最小限制
                    RECT rc; GetClientRect(hwnd, &rc);
                    int w = rc.right - rc.left, h = rc.bottom - rc.top;
                    if (w < minW || h < minH) {
                        SetWindowPos(hwnd, NULL, 0, 0, max(w, minW), max(h, minH), SWP_NOMOVE | SWP_NOZORDER);
                        GetClientRect(hwnd, &rc); w = rc.right - rc.left; h = rc.bottom - rc.top;
                    }
                    // 重新布局与重绘
                    drawStaticUI(); renderInput(); if (pwdOverlay) renderPwdOverlay(); if (lbOverlay) renderLeaderboardOverlay(); if (winOverlay) renderWinOverlay();
                }
            }
        }

        // 结束界面
        cleardevice(); settextcolor(YELLOW); settextstyle(24, 0, _T("黑体"));
        outtextxy(120, 120, L"游戏结束!");
        outtextxy(90, 160, (L"最终分数: " + to_wstring(score)).c_str());
        outtextxy(90, 190, (L"总共猜测: " + to_wstring(attempts)).c_str());
        outtextxy(60, 230, L"按任意键退出...");
        int chPause = _getch(); (void)chPause;
        // 记忆当前窗口尺寸
        RECT rc; GetClientRect(hwnd, &rc);
        saveWindowSize(rc.right - rc.left, rc.bottom - rc.top);
        closegraph();
    }
};

int main() {
    // 控制台引导信息
    cout << "======================" << endl;
    cout << "begin..." << endl;
    system("pause");

    GuessGame game;
    game.run();
    return 0;
}

// 简单的窗口尺寸记忆：保存到 config/window.txt
void saveWindowSize(int w, int h) {
    CreateDirectoryW(L"config", NULL);
    ofstream f("config\\window.txt", ios::out | ios::trunc);
    if (f.is_open()) { f << w << " " << h; f.close(); }
}
void loadWindowSize(int& w, int& h) {
    ifstream f("config\\window.txt");
    if (f.is_open()) { f >> w >> h; f.close(); }
}
