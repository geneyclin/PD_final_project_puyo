# 《C++ 魔法氣泡雙人對戰》程式碼保母級詳解 — 網路篇（Socket & UDP Hole Punching）

這份文件帶你看懂我們如何用純 C++ 的 **Unix/Linux Socket Programming（兼 Windows Winsock2）**，做出「**中央世界伺服器（TCP）＋ 雙人 P2P 對戰（UDP Hole Punching）**」的混合式連線系統。

---

## 一、 整體網路架構設計（為什麼用 TCP + UDP 混合？）

如果只用單一協定，各自會有缺點：
- **TCP** 可靠、保證順序不掉包，最適合拿來做「帳號註冊、登入、排行榜、開關房、回報世界戰績」；但如果拿 TCP 傳即時對戰畫面，一旦網路微卡就會觸發重傳停頓（Head-of-Line Blocking），而且 TCP 做 NAT 穿透比 UDP 難很多。
- **UDP** 延遲低、且能實作 **UDP Hole Punching（NAT 打洞）** 讓兩台在不同 Wi-Fi / 路由器底下的電腦直接 P2P 互傳對戰封包，不用所有遊戲流量都塞在 Server 上。

因此，我們的架構切成這樣：

```text
                  [ 中央世界伺服器 server.cpp ]
                  同時監聽 TCP 5555 與 UDP 5555
                   /                         \
      TCP 5555    /                           \    TCP 5555
   (帳號/大廳/戰績)                             (帳號/大廳/戰績)
                 /                             \
        [ Client A (Host) ] ◄═══ UDP P2P ═══► [ Client B (Guest) ]
        先對 Server 送 UDP_HOST              先對 Server 送 UDP_JOIN
        取得 B 的公網/區網 IP:Port           取得 A 的公網/區網 IP:Port
```

---

## 二、 逐模組保母級講解

### 1. `Network.h` / `Network.cpp`：跨平台 Socket 抽象層

為了讓 **Linux 版 (`./puyo`, `./server`)** 與 **Windows 版 (`puyo.exe`, `server.exe`)** 用同一份程式碼編譯且能**跨系統互相連線**，`Network.cpp` 用 `#ifdef _WIN32` 把系統差異全部包起來：

| 功能 | Windows (`<winsock2.h>`) | Linux / Unix (`<sys/socket.h>`) |
| :--- | :--- | :--- |
| 初始化／結束 | `WSAStartup()` / `WSACleanup()` | 不需要（直接回傳 `true`） |
| Socket 型別 | `SOCKET`（失敗為 `INVALID_SOCKET`） | `int`（失敗為 `-1`） |
| 關閉 Socket | `closesocket(sock)` | `close(sock)` |
| 設為非阻塞 (Non-blocking) | `ioctlsocket(sock, FIONBIO, &mode)` (`mode = 1`) | `fcntl(sock, F_SETFL, flags \| O_NONBLOCK)` |
| 地址長度型別 | `int` | `socklen_t` |

#### 兩個必知實戰細節（報告／口試超加分！）
1. **為什麼 `netTcpAccept()` 裡面要特別呼叫 `netSetBlocking(clientSock)`？**
   - 在 Windows Winsock2 中，如果監聽用的 `listenSock` 設成非阻塞模式，`accept()` 回傳的新連線 `clientSock` **會繼承非阻塞屬性**！
   - 結果就是剛連進來時，資料可能晚了幾微秒才到，Server 呼叫 `recv()` 會立刻收到 `WSAEWOULDBLOCK` 而誤以為斷線，直接把 Client 踢掉。加上 `netSetBlocking(clientSock)` 轉回阻塞模式後，Windows 與 Linux 行為就 100% 一致了。
2. **`netDetectLocalIp()` 怎麼不靠系統指令查出本機區網 IP？**
   - 建一個暫時的 UDP Socket，對外網位址 `8.8.8.8:53` 呼叫 `connect()`（**UDP 的 `connect()` 不會真的送任何封包出去**，只會請作業系統核心幫忙查路由表：連外網該走哪一張網卡），再用 `getsockname()` 讀出該 Socket 綁定的本地 IP（例如 `192.168.1.164`）。
   - 這個區網 IP 超重要：如果兩位玩家在**同一個 Wi-Fi / 路由器**下打洞，很多路由器不支援「對自己的公網 IP 繞回來（Hairpin NAT）」，多帶一組區網 IP 就能讓同區網直接打通！

---

### 2. `server.cpp`：單執行緒非阻塞「世界紀錄 ＋ NAT 媒合」伺服器

`WorldServer` 沒有開一堆複雜的多執行緒（`std::thread`），而是用一個乾淨的 **`while (true)` 非阻塞主迴圈（每 10ms 輪詢一次）** 同時處理 TCP 與 UDP：

#### (1) TCP 通道：世界帳號、房間大廳與世界戰績
每次 Client 發起一次短連線送出一行純文字指令（以 `\n` 結尾），Server 處理完回應後關閉該次 TCP 連線：
- `REGISTER <user> <pass>`：檢查名稱是否重複，寫入 `world_accounts.txt`。
- `LOGIN <user> <pass>`：驗證帳密並回傳 `OK <wins> <losses> <bestChain> <highScore>`。
- `LEADERBOARD`：複製帳號列表並用重載的 `Account::operator>` 排序，回傳前 15 名 `RANK ...` 與最近 10 筆 `MATCH ...`，最後送 `END`。
- `CREATE_ROOM <hostUser> <targetWins>`：產生房號（從 101 起跳）並回傳 `OK <roomId>`。
- `LIST_ROOMS`：只列出「還沒配對」且「60 秒內還有 UDP 心跳」的活躍房間。
- `CLOSE_ROOM <roomId>`：房主按 `ESC` 取消開房時移除房間。
- `REPORT_MATCH <roomId> <p1> <p2> ...`：完賽後由雙方回報戰績，Server 用 `rooms[rIdx].reported` **去重**，確保同一場比賽只會計入世界紀錄 (`world_records.txt`) 與玩家戰績一次！

#### (2) UDP 通道：NAT 端點交換與保底轉發
- `UDP_HOST <roomId> <lanIp> <lanPort>`：房主每 400ms 送一次心跳。Server 從 `recvfrom()` 的 `sockaddr_in` 取得路由器轉換後的**公網 `hostPubEp`**，並記錄房主自報的**區網 `hostLanEp`**。
- `UDP_JOIN <roomId> <guestUser> <lanIp> <lanPort>`：挑戰者加入時，Server 記下 **`guestPubEp`** 與 **`guestLanEp`**，立刻呼叫 `sendPeerInfoToBoth()` 把對方的公網與區網端點交給彼此，正式啟動打洞！
- `RELAY <roomId> <fromRole> <payload...>`：如果雙方都在嚴格對稱型 NAT（Symmetric NAT）下導致打洞失敗，Client 會自動把封包加上 `RELAY` 前綴寄給 Server，Server 再查表轉發給另一方，保證 100% 連得上。

---

### 3. `OnlineClient.h` / `OnlineClient.cpp`：UDP Hole Punching 與對戰同步

#### (1) UDP Hole Punching 怎麼打通？（`performUdpHolePunch()`）
為什麼需要「同一個 UDP Socket」？
因為家用路由器（NAT）會為「內部 `192.168.1.x:PortA` → 外部 `Server:5555`」建立一個映射洞口 `PublicIP:PortX`。Client 必須用**同一個綁定好 `PortA` 的 `udpSock`** 去打洞，路由器才會沿用同一個映射通道：

```text
  Host (Client A)                  Server (5555)                 Guest (Client B)
        │                                │                               │
        ├─── UDP_HOST (打開 NAT A 洞口) ─►│                               │
        │                                │◄── UDP_JOIN (打開 NAT B 洞口) ─┤
        │◄── PEER_INFO (B 公網/區網位址) ─┼──► PEER_INFO (A 公網/區網位址) ─►│
        │                                │                               │
        ├─────── PUNCH (試圖敲開 B) ──────┼──────► (若還沒打通會被 NAT B 丟掉)
        │ (被 NAT A 丟掉) ◄──────────────┼────── PUNCH (B 也敲過來了!) ───┤
        │                                │                               │
        │  ★ 此時雙方 NAT 都記住了對方位址 ★                               │
        ├─────── PUNCH / PUNCH_ACK ──────┼──────────────────────────────►│
        │◄────── PUNCH_ACK ──────────────┼───────────────────────────────┤
        │                                │                               │
        └══════════════ 雙向 P2P 直連建立完成，開始即時對戰！ ═══════════════┘
```

- 在 `performUdpHolePunch()` 中，雙方會在 **3.5 秒（35 次 × 100ms）** 內同時對對手的**公網端點**與**區網端點**發送 `PUNCH`；一旦收到對方的 `PUNCH` 或 `PUNCH_ACK`，就回傳 `PUNCH_ACK` 並鎖定成功的 `lockedPeerEp`。
- 如果 3.5 秒後仍未收到對方的 P2P 回應（代表遇到對稱型 NAT），自動將 `useServerRelay = true`，無縫改走 Server `RELAY` 轉發。

#### (2) UDP 會掉包怎麼辦？「雙軌同步策略」（`runOnlineMatch()`）
在 45ms 一幀的對戰迴圈裡，封包分成兩種重要程度處理：

1. **即時盤面快照 `SNAP <snapSeq> <盤面72字元 + 分數/勝場/NEXT...>`**
   - 允許偶爾掉包！每一幀都送出最新快照，接收端只要比較 `sSeq > lastPeerSnapSeq`，把遲到的舊封包直接丟掉，永遠只套用最新的盤面（`peer.applyRemoteSnapshot()`）。
   - 為了同時呈現「旋轉軸心 `{R}`」與「亮白下砸干擾 `[@]`」，`Player::serializeSnapshot()` 把盤面 12×6 = 72 格壓成單行字串（`0~5` 代表空格與顏色，`a~d` 代表四色軸心，`6` 代表下砸中的亮白干擾氣泡）。

2. **關鍵事件 `EVT <seq> <內容>` ＋ `ACK <seq>` 可靠重傳**
   - 開局配牌種子（`SEED`）、消除送出的干擾氣泡（`GARBAGE`）、頂端敗北（`TOPOUT`）、中途離開（`QUIT`）**絕對不能掉包**！
   - 發送方把事件放進 `outEvents` 佇列，每 3 幀（約 135ms）重送一次，直到收到對方回傳的 `ACK <seq>` 才從佇列移除。
   - 接收方每次收到 `EVT <pSeq>` 會立刻回傳 `ACK <pSeq>`，並檢查 `processedPeerSeqs` 記錄已處理過的序號——**就算網路延遲讓對方重送了好幾次 `GARBAGE 12`，我方也只會執行一次**，不會重複扣血或重複加干擾氣泡！

#### (3) 小巧思：`attackSink` 如何無痛複用單機的相殺邏輯？
在單機模式中，`me.updateTick(opponent, ...)` 會直接呼叫 `me.attack(opponent)` 把抵銷後剩餘的干擾氣泡加進對手的 `pendingNuisance`。
在線上模式裡，對手在遠端另一台電腦上，所以我們放了一個暫時的替身物件 `Player attackSink("Sink", 999)`：
1. 本機先呼叫 `me.updateTick(attackSink, peerChaining)`：一樣執行本機的消除計分與**抵銷我方頭頂的預告干擾**。
2. 抵銷完如果有多的攻擊力，`me.attack(attackSink)` 會把它存進 `attackSink.getPendingNuisance()`。
3. 迴圈下一行立刻檢查 `if (attackSink.getPendingNuisance() > 0)`，把這個數字抽出來打包成 `EVT <seq> GARBAGE <round> <amt>` 透過 UDP 寄給遠端對手！
這樣完全不用重寫兩套攻擊與相殺邏輯，程式碼既精簡又不會出錯。
