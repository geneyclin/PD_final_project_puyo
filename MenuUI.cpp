#include "MenuUI.h"
#include "Game.h"
#include "Network.h"
#include "Utils.h"

#include <functional>
#include <memory>
#include <sstream>

#include <ftxui/component/component.hpp>
#include <ftxui/component/component_options.hpp>
#include <ftxui/component/event.hpp>
#include <ftxui/component/screen_interactive.hpp>
#include <ftxui/dom/elements.hpp>

using namespace ftxui;

namespace {

const Color kAccent  = Color::Cyan;
const Color kGo      = Color::Green;
const Color kDanger  = Color::Red;

// ---------------------------------------------------------
// 共用的小型 UI 元件
// ---------------------------------------------------------

// 單行按鈕：[ 文字 ]，取得焦點時反白
Component ActionButton(const std::string& label, std::function<void()> onClick,
                       Color accent = kAccent) {
    ButtonOption opt;
    opt.transform = [accent](const EntryState& s) {
        Element body = text(" " + s.label + " ");
        if (s.focused) {
            body = body | bold | color(Color::Black) | bgcolor(accent);
        } else {
            body = body | color(accent);
        }
        return hbox({text("["), body, text("]")});
    };
    return Button(label, std::move(onClick), opt);
}

// 包裝單行輸入框：讓 ↑ / ↓ 直接交給外層容器切換欄位，
// 而不是先被 Input 拿去移動游標
class VerticalNavPassthrough : public ComponentBase {
public:
    explicit VerticalNavPassthrough(Component child) {
        Add(std::move(child));
    }

    bool OnEvent(Event event) override {
        if (event == Event::ArrowUp || event == Event::ArrowDown) {
            return false;
        }
        return ComponentBase::OnEvent(event);
    }
};

// 單行輸入框；Enter 觸發 onEnter（通常是跳到下一欄或送出）
Component TextField(std::string* content, const std::string& placeholder,
                    bool password, std::function<void()> onEnter) {
    InputOption opt = InputOption::Default();
    opt.password = password;
    opt.multiline = false;
    opt.on_enter = std::move(onEnter);
    opt.transform = [](InputState s) {
        if (s.is_placeholder) {
            s.element |= dim;
        }
        if (s.focused) {
            s.element |= inverted;
        } else {
            s.element |= underlined;
        }
        return s.element;
    };
    return Make<VerticalNavPassthrough>(Input(content, placeholder, opt));
}

// 水平切換列（帶 on_change）
Component Switcher(const std::vector<std::string>* entries, int* selected,
                   std::function<void()> onChange = [] {}) {
    MenuOption opt = MenuOption::Toggle();
    opt.entries = entries;
    opt.selected = selected;
    opt.focused_entry = *selected;  // 讓鍵盤焦點從目前選中的項目開始
    opt.on_change = std::move(onChange);
    // 以 ● / ○ 呈現（類似單選按鈕），避免分隔線與外框黏在一起
    opt.elements_infix = [] { return text("  "); };
    opt.entries_option.transform = [](const EntryState& s) {
        Element e = text((s.active ? "● " : "○ ") + s.label);
        if (s.focused) {
            return e | bold | color(Color::Black) | bgcolor(kAccent);
        }
        if (s.active) {
            return e | bold | color(kAccent);
        }
        return e | dim;
    };
    return Menu(opt);
}

// 容器包裝：當目前選到的子元件被 Maybe 隱藏時（例如登出後「登出」按鈕消失），
// 自動把焦點移到第一個看得到的子元件，避免鍵盤操作卡在看不見的元件上。
// 修正動作登記在 fixers 中，由最外層在每次繪製與處理按鍵前統一執行。
typedef std::vector<std::function<void()> > FocusFixers;

Component SafeContainer(Components children, bool horizontal, FocusFixers& fixers) {
    std::shared_ptr<int> selector = std::make_shared<int>(0);
    Component container = horizontal ? Container::Horizontal(children, selector.get())
                                     : Container::Vertical(children, selector.get());
    fixers.push_back([children, selector] {
        if (children.empty() || children[*selector]->Focusable()) {
            return;
        }
        for (size_t i = 0; i < children.size(); i++) {
            if (children[i]->Focusable()) {
                *selector = static_cast<int>(i);
                return;
            }
        }
    });
    return container;
}

// 表單列：左側標籤、中間欄位、右側提示（fieldWidth = 0 代表不限制寬度，給切換列使用）
Element FormRow(const std::string& label, Element field, const std::string& hint = "",
                int fieldWidth = 22) {
    if (fieldWidth > 0) {
        field = field | size(WIDTH, EQUAL, fieldWidth);
    }
    return hbox({
        text(label) | size(WIDTH, EQUAL, 12),
        field,
        text("  "),
        text(hint) | dim,
    });
}

Element SectionTitle(const std::string& title) {
    return hbox({text("▍") | color(kAccent), text(title) | bold});
}

Element MessageLine(const UiMessage& msg) {
    if (msg.text.empty()) {
        return text("");
    }
    if (msg.level == UiMessage::ERR) {
        return paragraph("✗ " + msg.text) | color(kDanger);
    }
    if (msg.level == UiMessage::SUCCESS) {
        return paragraph("✓ " + msg.text) | color(kGo);
    }
    return paragraph("• " + msg.text) | color(Color::Yellow);
}

Element Badge(const std::string& label, const std::string& value, bool on) {
    return hbox({
        text(" " + label + " ") | bold | color(Color::Black) | bgcolor(on ? kGo : Color::GrayDark),
        text(" " + value + " ") | (on ? bold : dim),
    });
}

std::string AccountSummary(int wins, int losses, int bestChain) {
    return intToString(wins) + " 勝 " + intToString(losses) + " 敗 · 最高連鎖 " +
           intToString(bestChain);
}

// 固定欄寬的表格列（中文字寬度由 FTXUI 自動處理）
Element TableRow(const std::vector<std::string>& cells, const std::vector<int>& widths,
                 bool header = false) {
    Elements cols;
    for (size_t i = 0; i < cells.size(); i++) {
        Element cell = text(cells[i]);
        if (i < widths.size()) {
            cell = cell | size(WIDTH, EQUAL, widths[i]);
        }
        cols.push_back(cell);
    }
    Element row = hbox(std::move(cols));
    return header ? (row | bold | color(kAccent)) : row;
}

}  // namespace

// =========================================================
// MenuUI 成員函式
// =========================================================
MenuUI::MenuUI(Game& g)
    : game(g),
      online(g.getOnlineClient()),
      navSelected(0),
      localWinsIndex(g.getTargetWins() - 1),
      accountMode(0),
      loginSlot(0),
      regBind(1),
      onlineStep(0),
      serverVerified(false),
      serverIpInput(g.getOnlineClient().getServerIp()),
      serverPortInput(intToString(g.getOnlineClient().getServerPort())),
      worldMode(0),
      worldAuthView(0),
      roomSelected(0),
      hostWinsIndex(1),
      directMode(0),
      directNickInput("Player1"),
      directIpInput("127.0.0.1"),
      directPortInput("6000"),
      directWinsIndex(1),
      cachedLocalIp(netDetectLocalIp()),
      rankMode(0),
      worldRankLoaded(false) {}

void MenuUI::refreshRooms() {
    std::string msg;
    bool ok = online.fetchRooms(rooms, msg);
    roomEntries.clear();
    for (size_t i = 0; i < rooms.size(); i++) {
        std::string line = "#" + intToString(rooms[i].roomId) + "  " +
                           padRight(rooms[i].hostName, 14) +
                           "搶 " + intToString(rooms[i].targetWins) + " 勝";
        roomEntries.push_back(line);
    }
    if (roomSelected >= static_cast<int>(roomEntries.size())) {
        roomSelected = 0;
    }
    onlineMsg = UiMessage(msg, ok ? UiMessage::INFO : UiMessage::ERR);
}

void MenuUI::refreshWorldRank() {
    std::string msg;
    bool ok = online.fetchLeaderboard(worldRanks, worldMatches, msg);
    worldRankLoaded = ok;
    rankMsg = UiMessage(msg, ok ? UiMessage::SUCCESS : UiMessage::ERR);
}

MenuRequest MenuUI::show() {
    ScreenInteractive screen = ScreenInteractive::Fullscreen();
    MenuRequest request;

    FocusFixers fixers;
    auto SafeVertical = [&](Components children) {
        return SafeContainer(std::move(children), false, fixers);
    };
    auto SafeHorizontal = [&](Components children) {
        return SafeContainer(std::move(children), true, fixers);
    };
    auto runFixers = [&] {
        for (size_t i = 0; i < fixers.size(); i++) {
            fixers[i]();
        }
    };

    auto exitWith = [&](MenuRequest::Action action) {
        request.action = action;
        screen.Exit();
    };

    worldAuthView = online.loggedIn() ? 1 : 0;
    if (onlineStep == 2 && online.loggedIn()) {
        refreshRooms();  // 從對戰返回時自動更新房間列表
    }

    // =====================================================
    // 分頁 1：本機對戰
    // =====================================================
    static const std::vector<std::string> kWinsEntries = {
        "搶 1 勝", "搶 2 勝", "搶 3 勝", "搶 4 勝", "搶 5 勝"};

    auto localWinsToggle = Switcher(&kWinsEntries, &localWinsIndex,
                                    [&] { game.setTargetWins(localWinsIndex + 1); });
    auto startLocalBtn = ActionButton("▶ 開始對戰", [&] {
        game.setTargetWins(localWinsIndex + 1);
        exitWith(MenuRequest::LOCAL_MATCH);
    }, kGo);

    auto playerCard = [&](int slot) {
        const Account* acc = game.getLoggedInAccount(slot);
        std::string tag = (slot == 1) ? "1P · 左側" : "2P · 右側";
        std::string keys = (slot == 1) ? "A D 移動  W/E Q 旋轉  S 加速"
                                       : "← → 移動  ↑/L K 旋轉  ↓ 加速";
        Element status = acc ? text(AccountSummary(acc->getWins(), acc->getLosses(),
                                                    acc->getBestChain())) | color(kGo)
                             : text("訪客（可到「本機帳號」登入）") | dim;
        return window(text(" " + tag + " "),
                      vbox({
                          text(game.getPlayerName(slot)) | bold,
                          status,
                          text(keys) | dim,
                      })) | flex;
    };

    auto localPage = Renderer(Container::Vertical({localWinsToggle, startLocalBtn}), [&] {
        int wins = localWinsIndex + 1;
        return vbox({
            SectionTitle(" 同機雙人對戰"),
            text(""),
            hbox({playerCard(1), text(" "), playerCard(2)}),
            text(""),
            hbox({text("賽制    "), localWinsToggle->Render(),
                  text("   BO" + intToString(wins * 2 - 1)) | dim}),
            text(""),
            startLocalBtn->Render(),
            text(""),
            text("提示：開始前請把輸入法切換為英文 (ENG)，對戰中 P 暫停、ESC 離開。") | dim,
        });
    });

    // =====================================================
    // 分頁 2：本機帳號（登入 / 註冊）
    // =====================================================
    static const std::vector<std::string> kAccountModes = {"登入", "註冊新帳號"};
    static const std::vector<std::string> kSlotEntries = {"1P（左側）", "2P（右側）"};
    static const std::vector<std::string> kBindEntries = {"暫不登入", "登入 1P", "登入 2P"};

    auto nextFreeSlot = [&]() -> int {
        if (!game.isPlayerLoggedIn(1)) return 1;
        if (!game.isPlayerLoggedIn(2)) return 2;
        return 0;
    };

    Component loginUserIn;
    Component regUserIn;

    auto doLocalLogin = [&] {
        std::string msg;
        bool ok = game.loginPlayer(loginSlot + 1, loginUser, loginPass, msg);
        accountMsg = UiMessage(msg, ok ? UiMessage::SUCCESS : UiMessage::ERR);
        loginPass.clear();
        if (ok) {
            loginUser.clear();
            loginUserIn->TakeFocus();
            int freeSlot = nextFreeSlot();
            if (freeSlot != 0) {
                loginSlot = freeSlot - 1;  // 自動切到另一位尚未登入的玩家
            }
        }
    };

    auto doLocalRegister = [&] {
        std::string msg;
        bool ok = game.registerAccount(regUser, regPass, regConfirm, regBind, msg);
        accountMsg = UiMessage(msg, ok ? UiMessage::SUCCESS : UiMessage::ERR);
        regPass.clear();
        regConfirm.clear();
        if (ok) {
            regUser.clear();
            regUserIn->TakeFocus();
            regBind = nextFreeSlot();
        }
    };

    auto loginPassIn = TextField(&loginPass, "密碼", true, doLocalLogin);
    loginUserIn = TextField(&loginUser, "帳號名稱", false, [&] { loginPassIn->TakeFocus(); });
    auto loginSlotToggle = Switcher(&kSlotEntries, &loginSlot);
    auto loginBtn = ActionButton("登入", doLocalLogin);
    auto loginForm = Container::Vertical({loginSlotToggle, loginUserIn, loginPassIn, loginBtn});

    auto regConfirmIn = TextField(&regConfirm, "再輸入一次", true, doLocalRegister);
    auto regPassIn = TextField(&regPass, "至少 4 個字元", true, [&] { regConfirmIn->TakeFocus(); });
    regUserIn = TextField(&regUser, "3~12 個英數字元", false, [&] { regPassIn->TakeFocus(); });
    auto regBindToggle = Switcher(&kBindEntries, &regBind);
    auto regBtn = ActionButton("建立帳號", doLocalRegister, kGo);
    auto regForm = Container::Vertical({regUserIn, regPassIn, regConfirmIn, regBindToggle, regBtn});

    auto accountModeToggle = Switcher(&kAccountModes, &accountMode, [&] { accountMsg = UiMessage(); });
    auto accountForms = Container::Tab({loginForm, regForm}, &accountMode);

    auto logoutBtn1 = ActionButton("登出", [&] {
        game.logoutPlayer(1);
        accountMsg = UiMessage("1P 已登出，恢復為訪客。", UiMessage::INFO);
    }, kDanger) | Maybe([&] { return game.isPlayerLoggedIn(1); });
    auto logoutBtn2 = ActionButton("登出", [&] {
        game.logoutPlayer(2);
        accountMsg = UiMessage("2P 已登出，恢復為訪客。", UiMessage::INFO);
    }, kDanger) | Maybe([&] { return game.isPlayerLoggedIn(2); });

    auto accountContainer = SafeVertical({
        SafeHorizontal({logoutBtn1, logoutBtn2}),
        accountModeToggle,
        accountForms,
    });

    auto identityLine = [&](int slot, Component logoutBtn) {
        bool on = game.isPlayerLoggedIn(slot);
        return hbox({
            Badge(intToString(slot) + "P", game.getPlayerName(slot), on),
            text(on ? " 已登入 " : " 訪客 ") | dim,
            logoutBtn->Render(),
        }) | flex;
    };

    auto accountPage = Renderer(accountContainer, [&] {
        Element form;
        if (accountMode == 0) {
            form = vbox({
                FormRow("登入到", loginSlotToggle->Render(), "", 0),
                FormRow("帳號", loginUserIn->Render()),
                FormRow("密碼", loginPassIn->Render(), "Enter 送出"),
                text(""),
                loginBtn->Render(),
            });
        } else {
            form = vbox({
                FormRow("帳號", regUserIn->Render(), "3~12 字元，不含空白"),
                FormRow("密碼", regPassIn->Render(), "至少 4 字元"),
                FormRow("確認密碼", regConfirmIn->Render()),
                FormRow("完成後", regBindToggle->Render(), "", 0),
                text(""),
                regBtn->Render(),
            });
        }
        return vbox({
            SectionTitle(" 目前玩家"),
            hbox({identityLine(1, logoutBtn1), identityLine(2, logoutBtn2)}),
            text(""),
            hbox({SectionTitle(" 帳號操作  "), accountModeToggle->Render()}),
            text(""),
            form,
            text(""),
            MessageLine(accountMsg),
            filler(),
            text("帳號資料儲存在 accounts.txt，登入後完賽戰績會自動累積。") | dim,
        });
    });

    // =====================================================
    // 分頁 3：線上對戰（① 伺服器 → ② 帳號 → ③ 大廳）
    // =====================================================
    std::vector<std::string> stepEntries(3);
    auto syncOnline = [&] {
        worldAuthView = online.loggedIn() ? 1 : 0;
        stepEntries[0] = std::string(serverVerified ? "✓" : "1") + " 伺服器";
        stepEntries[1] = std::string(online.loggedIn() ? "✓" : "2") + " 線上帳號";
        stepEntries[2] = "3 對戰大廳";
    };
    syncOnline();

    auto onStepChange = [&] {
        onlineMsg = UiMessage();
        if (onlineStep == 2 && online.loggedIn()) {
            refreshRooms();
        }
    };
    auto stepToggle = Switcher(&stepEntries, &onlineStep, onStepChange);

    auto goToStep = [&](int step) {
        onlineStep = step;
        syncOnline();
        if (step == 2 && online.loggedIn()) {
            refreshRooms();
        }
    };

    // ---- ① 伺服器 ----
    auto doConnect = [&] {
        std::string msg;
        if (!online.setServer(serverIpInput, serverPortInput, msg)) {
            onlineMsg = UiMessage(msg, UiMessage::ERR);
            return;
        }
        serverVerified = online.testConnection(msg);
        syncOnline();
        if (!serverVerified) {
            onlineMsg = UiMessage(msg, UiMessage::ERR);
            return;
        }
        goToStep(online.loggedIn() ? 2 : 1);
        onlineMsg = UiMessage(msg, UiMessage::SUCCESS);
    };
    auto portIn = TextField(&serverPortInput, "5555", false, doConnect);
    auto ipIn = TextField(&serverIpInput, "127.0.0.1", false, [&] { portIn->TakeFocus(); });
    auto connectBtn = ActionButton("連線", doConnect, kGo);
    auto serverForm = Container::Vertical({ipIn, portIn, connectBtn});

    auto renderServerStep = [&] {
        return vbox({
            FormRow("伺服器 IP", ipIn->Render(), "同機測試用 127.0.0.1"),
            FormRow("Port", portIn->Render(), "server 預設 5555"),
            text(""),
            connectBtn->Render(),
            text(""),
            paragraph("跨電腦連線時，請輸入執行 ./server 那台主機的區網或公網 IP。") | dim,
        });
    };

    // ---- ② 線上帳號 ----
    static const std::vector<std::string> kWorldModes = {"登入", "註冊"};
    auto doWorldAuth = [&] {
        std::string msg;
        bool ok = (worldMode == 0) ? online.login(worldUser, worldPass, msg)
                                   : online.registerAccount(worldUser, worldPass, worldConfirm, msg);
        worldPass.clear();
        worldConfirm.clear();
        if (!ok) {
            onlineMsg = UiMessage(msg, UiMessage::ERR);
            syncOnline();
            return;
        }
        serverVerified = true;
        goToStep(2);
        onlineMsg = UiMessage(msg + " " + onlineMsg.text, UiMessage::SUCCESS);
    };

    auto worldConfirmIn = TextField(&worldConfirm, "再輸入一次", true, doWorldAuth);
    auto worldPassIn = TextField(&worldPass, "密碼", true, [&] {
        if (worldMode == 1) {
            worldConfirmIn->TakeFocus();
        } else {
            doWorldAuth();
        }
    });
    auto worldUserIn = TextField(&worldUser, "帳號名稱", false, [&] { worldPassIn->TakeFocus(); });
    auto worldModeToggle = Switcher(&kWorldModes, &worldMode, [&] { onlineMsg = UiMessage(); });
    auto worldSubmitBtn = ActionButton("送出", doWorldAuth, kGo);
    auto worldAuthForm = SafeVertical({
        worldModeToggle,
        worldUserIn,
        worldPassIn,
        worldConfirmIn | Maybe([&] { return worldMode == 1; }),
        worldSubmitBtn,
    });

    auto toLobbyBtn = ActionButton("前往對戰大廳", [&] { goToStep(2); }, kGo);
    auto worldLogoutBtn = ActionButton("登出", [&] {
        online.logout();
        syncOnline();
        onlineMsg = UiMessage("已登出世界帳號。", UiMessage::INFO);
    }, kDanger);
    auto worldLoggedView = Container::Horizontal({toLobbyBtn, worldLogoutBtn});
    auto accountStep = Container::Tab({worldAuthForm, worldLoggedView}, &worldAuthView);

    auto renderAccountStep = [&] {
        if (online.loggedIn()) {
            return vbox({
                hbox({text("已登入  "), text(online.getUsername()) | bold | color(kGo)}),
                text(AccountSummary(online.getWins(), online.getLosses(), online.getBestChain()) +
                     " · 最高分 " + intToString(online.getHighScore())) | dim,
                text(""),
                hbox({toLobbyBtn->Render(), text("  "), worldLogoutBtn->Render()}),
            });
        }
        Elements rows;
        rows.push_back(FormRow("操作", worldModeToggle->Render(), "", 0));
        rows.push_back(FormRow("帳號", worldUserIn->Render(), worldMode == 1 ? "3~12 字元" : ""));
        rows.push_back(FormRow("密碼", worldPassIn->Render(), worldMode == 1 ? "至少 4 字元" : "Enter 送出"));
        if (worldMode == 1) {
            rows.push_back(FormRow("確認密碼", worldConfirmIn->Render()));
        }
        rows.push_back(text(""));
        rows.push_back(worldSubmitBtn->Render());
        rows.push_back(text(""));
        rows.push_back(text("世界帳號儲存在伺服器上，與本機帳號分開。") | dim);
        return vbox(std::move(rows));
    };

    // ---- ③ 對戰大廳 ----
    auto doJoin = [&] {
        if (rooms.empty()) {
            onlineMsg = UiMessage("目前沒有可加入的房間，請先重新整理或自己開房。", UiMessage::ERR);
            return;
        }
        const RoomInfo& room = rooms[roomSelected];
        if (room.hostName == online.getUsername()) {
            onlineMsg = UiMessage("這是你自己開的房間，請用另一個帳號加入。", UiMessage::ERR);
            return;
        }
        request.roomId = room.roomId;
        exitWith(MenuRequest::JOIN_ROOM);
    };

    MenuOption roomMenuOpt = MenuOption::Vertical();
    roomMenuOpt.entries = &roomEntries;
    roomMenuOpt.selected = &roomSelected;
    roomMenuOpt.on_enter = doJoin;
    auto roomMenu = Menu(roomMenuOpt);
    auto refreshBtn = ActionButton("重新整理", [&] { refreshRooms(); });
    auto joinBtn = ActionButton("加入房間", doJoin, kGo);
    auto hostWinsToggle = Switcher(&kWinsEntries, &hostWinsIndex);
    auto hostBtn = ActionButton("建立房間", [&] {
        request.targetWins = hostWinsIndex + 1;
        exitWith(MenuRequest::HOST_ROOM);
    }, kGo);
    auto lobbyContainer = SafeVertical({
        roomMenu,
        Container::Horizontal({joinBtn, refreshBtn}),
        hostWinsToggle,
        hostBtn,
    });
    auto lobbyGuarded = lobbyContainer | Maybe([&] { return online.loggedIn(); });

    auto renderLobbyStep = [&] {
        if (!online.loggedIn()) {
            return vbox({
                text("請先完成「2 線上帳號」的登入或註冊，才能開房或加入對戰。") | color(Color::Yellow),
            });
        }
        Element list = roomEntries.empty()
                           ? text("（目前沒有等待中的房間）") | dim
                           : roomMenu->Render() | vscroll_indicator | frame |
                                 size(HEIGHT, LESS_THAN, 6);
        return vbox({
            hbox({text("加入別人的房間") | bold, filler(),
                  text(online.getUsername() + " @ " + online.getServerIp()) | dim}),
            list | border,
            hbox({joinBtn->Render(), text("  "), refreshBtn->Render()}),
            text(""),
            text("或自己開一間房") | bold,
            hbox({text("賽制  "), hostWinsToggle->Render(), text("  "), hostBtn->Render()}),
        });
    };

    auto onlineSteps = Container::Tab({serverForm, accountStep, lobbyGuarded}, &onlineStep);
    auto onlineContainer = SafeVertical({stepToggle, onlineSteps});
    auto onlinePage = Renderer(onlineContainer, [&] {
        syncOnline();
        Element body;
        if (onlineStep == 0) {
            body = renderServerStep();
        } else if (onlineStep == 1) {
            body = renderAccountStep();
        } else {
            body = renderLobbyStep();
        }
        return vbox({
            hbox({SectionTitle(" 線上 P2P 對戰  "), stepToggle->Render()}),
            text(""),
            body,
            text(""),
            MessageLine(onlineMsg),
            filler(),
            text("配對後會自動進行 UDP Hole Punching，打洞失敗會自動改用伺服器轉發。") | dim,
        });
    });

    // =====================================================
    // 分頁 4：免 Server IP 直連對戰
    // =====================================================
    static const std::vector<std::string> kDirectModes = {
        "當房主等待連入 (Host)", "輸入對方 IP 加入 (Join)"};

    auto parsePort = [](const std::string& textVal, int& outPort) -> bool {
        std::istringstream iss(textVal);
        char extra = 0;
        if (!(iss >> outPort) || (iss >> extra)) return false;
        return outPort >= 1024 && outPort <= 65535;
    };

    auto startDirectHost = [&] {
        if (!isPlainToken(directNickInput) || directNickInput.length() > 12) {
            directMsg = UiMessage("暱稱請輸入 1~12 個不含空白的英數字元！", UiMessage::ERR);
            return;
        }
        int portNum = 0;
        if (!parsePort(directPortInput, portNum)) {
            directMsg = UiMessage("Port 請輸入 1024 ~ 65535 之間的整數！", UiMessage::ERR);
            return;
        }
        directMsg = UiMessage();
        request.nickname = directNickInput;
        request.directPort = portNum;
        request.targetWins = directWinsIndex + 1;
        exitWith(MenuRequest::DIRECT_HOST);
    };

    auto startDirectJoin = [&] {
        if (!isPlainToken(directNickInput) || directNickInput.length() > 12) {
            directMsg = UiMessage("暱稱請輸入 1~12 個不含空白的英數字元！", UiMessage::ERR);
            return;
        }
        if (!isPlainToken(directIpInput)) {
            directMsg = UiMessage("請輸入有效的對方 IP 位址（如 192.168.x.x）！", UiMessage::ERR);
            return;
        }
        int portNum = 0;
        if (!parsePort(directPortInput, portNum)) {
            directMsg = UiMessage("Port 請輸入 1024 ~ 65535 之間的整數！", UiMessage::ERR);
            return;
        }
        directMsg = UiMessage();
        request.nickname = directNickInput;
        request.directIp = directIpInput;
        request.directPort = portNum;
        exitWith(MenuRequest::DIRECT_JOIN);
    };

    auto directModeToggle = Switcher(&kDirectModes, &directMode, [&] { directMsg = UiMessage(); });

    auto directHostPortIn = TextField(&directPortInput, "6000", false, startDirectHost);
    auto directHostNickIn = TextField(&directNickInput, "Player1", false,
                                      [&] { directHostPortIn->TakeFocus(); });
    auto directWinsToggle = Switcher(&kWinsEntries, &directWinsIndex);
    auto directHostBtn = ActionButton("▶ 建立直連等待", startDirectHost, kGo);
    auto directHostForm = Container::Vertical({
        directHostNickIn, directHostPortIn, directWinsToggle, directHostBtn
    });

    auto directJoinPortIn = TextField(&directPortInput, "6000", false, startDirectJoin);
    auto directJoinIpIn = TextField(&directIpInput, "對方 IP", false,
                                    [&] { directJoinPortIn->TakeFocus(); });
    auto directJoinNickIn = TextField(&directNickInput, "Player2", false,
                                      [&] { directJoinIpIn->TakeFocus(); });
    auto directJoinBtn = ActionButton("▶ 連線開戰", startDirectJoin, kGo);
    auto directJoinForm = Container::Vertical({
        directJoinNickIn, directJoinIpIn, directJoinPortIn, directJoinBtn
    });

    auto directTabs = Container::Tab({directHostForm, directJoinForm}, &directMode);
    auto directContainer = Container::Vertical({directModeToggle, directTabs});

    auto directPage = Renderer(directContainer, [&] {
        Element formBody;
        if (directMode == 0) {
            int wins = directWinsIndex + 1;
            formBody = vbox({
                FormRow("我的暱稱", directHostNickIn->Render(), "1~12 英數字元"),
                FormRow("監聽 Port", directHostPortIn->Render(), "預設 6000（勿與運行中的 Server 同埠）"),
                FormRow("對戰賽制", directWinsToggle->Render(), "BO" + intToString(wins * 2 - 1), 0),
                text(""),
                directHostBtn->Render(),
            });
        } else {
            formBody = vbox({
                FormRow("我的暱稱", directJoinNickIn->Render(), "1~12 英數字元"),
                FormRow("房主 IP", directJoinIpIn->Render(), "同區網填對方區網 IP，同機測試填 127.0.0.1"),
                FormRow("房主 Port", directJoinPortIn->Render(), "房主設定的監聽 Port（預設 6000）"),
                text(""),
                directJoinBtn->Render(),
            });
        }

        return vbox({
            SectionTitle(" 免 Server 雙機 IP 直連"),
            text("不必開 server.exe！兩台電腦連同一個 Wi-Fi／手機熱點（或房主已設路由器轉發）即可直接對戰。") | dim,
            text(""),
            hbox({
                text(" 本機區網 IP ") | bold | color(Color::Black) | bgcolor(kAccent),
                text("  " + cachedLocalIp + "  ") | bold | color(kGo),
                text("（當房主時請把這個 IP 報給對手）") | dim,
            }),
            text(""),
            hbox({text("模式        "), directModeToggle->Render()}),
            separator(),
            formBody,
            text(""),
            MessageLine(directMsg),
            filler(),
        });
    });

    // =====================================================
    // 分頁 5：排行榜
    // =====================================================
    static const std::vector<std::string> kRankModes = {"本機排行", "本機戰績", "世界排行"};
    auto rankToggle = Switcher(&kRankModes, &rankMode, [&] {
        if (rankMode == 2 && !worldRankLoaded) {
            refreshWorldRank();
        }
    });
    auto worldRefreshBtn = ActionButton("重新整理", [&] { refreshWorldRank(); }) |
                           Maybe([&] { return rankMode == 2; });
    auto rankContainer = SafeVertical({rankToggle, worldRefreshBtn});

    auto rankPage = Renderer(rankContainer, [&] {
        Elements rows;
        if (rankMode == 0) {
            std::vector<int> widths = {5, 15, 7, 7, 10, 10};
            rows.push_back(TableRow({"名次", "玩家", "勝", "敗", "最高連鎖", "最高分"}, widths, true));
            std::vector<Account> sorted = game.getSortedAccounts();
            for (size_t i = 0; i < sorted.size(); i++) {
                rows.push_back(TableRow({"#" + intToString(static_cast<int>(i) + 1),
                                         sorted[i].getUsername(),
                                         intToString(sorted[i].getWins()),
                                         intToString(sorted[i].getLosses()),
                                         intToString(sorted[i].getBestChain()),
                                         intToString(sorted[i].getHighScore())},
                                        widths));
            }
            if (sorted.empty()) {
                rows.push_back(text("目前尚無已註冊的本機帳號。") | dim);
            }
        } else if (rankMode == 1) {
            const std::vector<MatchRecord>& recs = game.getRecords();
            int total = static_cast<int>(recs.size());
            for (int i = total - 1; i >= 0 && i >= total - 15; i--) {
                std::ostringstream oss;
                oss << recs[i];
                rows.push_back(text(intToString(i + 1) + ". " + oss.str()));
            }
            if (recs.empty()) {
                rows.push_back(text("目前尚無對戰紀錄，快開始第一場雙人對戰吧！") | dim);
            }
        } else {
            rows.push_back(hbox({text("伺服器 " + online.getServerIp() + ":" +
                                      intToString(online.getServerPort())) | dim,
                                 filler(), worldRefreshBtn->Render()}));
            for (size_t i = 0; i < worldRanks.size(); i++) {
                rows.push_back(text(worldRanks[i]));
            }
            if (!worldMatches.empty()) {
                rows.push_back(text(""));
                rows.push_back(text("全球近期完賽") | bold);
                for (size_t i = 0; i < worldMatches.size(); i++) {
                    rows.push_back(text("· " + worldMatches[i]) | dim);
                }
            }
            rows.push_back(text(""));
            rows.push_back(MessageLine(rankMsg));
        }
        return vbox({
            hbox({SectionTitle(" 排行榜  "), rankToggle->Render()}),
            text(""),
            vbox(std::move(rows)) | vscroll_indicator | frame | flex,
        });
    });

    // =====================================================
    // 分頁 5：遊戲說明
    // =====================================================
    auto helpPage = Renderer([] {
        std::vector<int> w = {14, 18, 22};
        return vbox({
            SectionTitle(" 遊戲規則"),
            paragraph("1. 每次落下一組 2 顆相連氣泡 (*)，大括號 {*} 代表旋轉軸心。依正統規則只能加速落下，不能瞬間下砸。"),
            paragraph("2. 上下左右相連 4 顆以上同色即消除；落下後再湊滿 4 顆會觸發「連鎖 (Chain)」。"),
            paragraph("3. 消除會轉換成干擾氣泡 [@] 送進對手預告區，對手放置且未消除時會砸落。"),
            paragraph("4. 相殺：干擾砸落前若自己先消除，可抵銷預告區干擾，多出的威力會反擊回去。"),
            paragraph("5. 頂端左起第 3 欄的紅色 X 被堵住即判定該局敗北。"),
            text(""),
            SectionTitle(" 按鍵配置"),
            TableRow({"", "1P（左側）", "2P（右側） / 線上"}, w, true),
            TableRow({"左右移動", "A / D", "← / →"}, w),
            TableRow({"順時針旋轉", "W 或 E", "↑ 或 L 或 ."}, w),
            TableRow({"逆時針旋轉", "Q", "K 或 ,"}, w),
            TableRow({"加速落下", "S（可按住）", "↓（可按住）"}, w),
            TableRow({"系統", "P 暫停", "ESC 離開對戰"}, w),
            text(""),
            text("線上模式下 WASD 與方向鍵都能操作自己的盤面。") | dim,
        });
    });

    // =====================================================
    // 分頁 6：離開
    // =====================================================
    auto quitBtn = ActionButton("確定離開遊戲", [&] { exitWith(MenuRequest::QUIT); }, kDanger);
    auto quitPage = Renderer(quitBtn, [&] {
        return vbox({
            SectionTitle(" 離開遊戲"),
            text(""),
            text("感謝遊玩《C++ 魔法氣泡雙人對戰》！"),
            text(""),
            quitBtn->Render(),
        });
    });

    // =====================================================
    // 外框：左側導覽列 + 右側分頁內容
    // =====================================================
    static const std::vector<std::string> kNavEntries = {
        "本機對戰", "本機帳號", "線上對戰", "IP 直連", "排行榜", "遊戲說明", "離開遊戲"};

    Component pages = Container::Tab(
        {localPage, accountPage, onlinePage, directPage, rankPage, helpPage, quitPage}, &navSelected);

    MenuOption navOpt = MenuOption::Vertical();
    navOpt.entries = &kNavEntries;
    navOpt.selected = &navSelected;
    navOpt.focused_entry = navSelected;
    navOpt.entries_option.transform = [](const EntryState& s) {
        Element e = text((s.active ? " ▶ " : "   ") + s.label + " ");
        if (s.focused) {
            return e | bold | color(Color::Black) | bgcolor(kAccent);
        }
        if (s.active) {
            return e | bold | color(kAccent);
        }
        return e;
    };
    navOpt.on_enter = [&] { pages->TakeFocus(); };
    Component nav = Menu(navOpt);

    Component layout = Container::Horizontal({nav, pages});

    Component root = Renderer(layout, [&] {
        runFixers();
        bool online1 = online.loggedIn();
        Element header = hbox({
            text(" PUYO PUYO eSPORTS ") | bold | color(Color::Black) | bgcolor(kAccent),
            text("  C++ 魔法氣泡對戰") | bold,
            filler(),
            Badge("1P", game.getPlayerName(1), game.isPlayerLoggedIn(1)),
            text(" "),
            Badge("2P", game.getPlayerName(2), game.isPlayerLoggedIn(2)),
            text(" "),
            Badge("線上", online1 ? online.getUsername() : "未登入", online1),
            text(" "),
        });

        Element footer = hbox({
            text(" ↑↓ ") | bold, text("移動  "),
            text("Enter / → ") | bold, text("進入分頁  "),
            text("Tab ") | bold, text("下一欄  "),
            text("Esc ") | bold, text("回到左側選單  "),
            text("滑鼠可直接點選") | dim,
        }) | dim;

        return vbox({
            header,
            hbox({
                window(text(" 選單 "), nav->Render()) | size(WIDTH, EQUAL, 16),
                window(text(" " + kNavEntries[navSelected] + " "), pages->Render()) | flex,
            }) | flex,
            footer,
        });
    });

    root |= CatchEvent([&](Event event) {
        runFixers();
        if (event == Event::Escape && !nav->Focused()) {
            nav->TakeFocus();
            return true;
        }
        return false;
    });

    screen.Loop(root);
    return request;
}
