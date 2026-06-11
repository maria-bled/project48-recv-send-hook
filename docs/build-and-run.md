# Сборка и запуск — пошаговая инструкция

## 1. Клонирование с submodule

```bash
git clone https://github.com/<your-username>/project48-recv-send-hook.git
cd project48-recv-send-hook
git submodule update --init --recursive
```

После этого в папке `MinHook/` появятся исходники MinHook.

---

## 2. Подключение MinHook в Visual Studio

В проекте HookDll уже прописан include-путь к `$(SolutionDir)MinHook\include`.  
Исходники MinHook нужно добавить вручную (раскомментировать строки в `HookDll.vcxproj`) **или** собрать MinHook как `.lib`:

### Вариант A — собрать MinHook.lib (рекомендуется)

1. Открыть `MinHook\build\VC17\MinHookVC17.sln`
2. Собрать конфигурацию **Release x64** → получится `MinHook\lib\libMinHook-x64-v141-mt.lib`
3. В `HookDll.vcxproj` раскомментировать секцию `<AdditionalLibraryDirectories>` и `<AdditionalDependencies>` с этим `.lib`

### Вариант B — добавить исходники напрямую

В `HookDll.vcxproj` раскомментировать четыре строки `<!-- <ClCompile Include="$(SolutionDir)MinHook\src\..."> -->`.

---

## 3. Сборка решения

1. Открыть `Project48.sln` в Visual Studio 2019/2022
2. Убедиться, что активна конфигурация **Release | x64**
3. **Build → Build Solution** (F7)

Результат в `bin\x64\Release\`:
- `HookDll.dll`
- `DllInjector.exe`
- `TestServer.exe`
- `TestClient.exe`

---

## 4. Тестирование (TCP)

Открыть три консоли от имени администратора (для инъекции нужны привилегии):

```
# Консоль 1 — сервер
cd bin\x64\Release
TestServer.exe tcp 9000
```

```
# Консоль 2 — запустить клиент и получить его PID
cd bin\x64\Release
start TestClient.exe tcp 127.0.0.1 9000
# PID виден в заголовке окна или через tasklist | findstr TestClient
```

```
# Консоль 3 — инъекция
cd bin\x64\Release
DllInjector.exe TestClient.exe HookDll.dll
```

Теперь в окне клиента введите любое сообщение — оно появится в `hook_traffic.log`.

---

## 5. Тестирование (UDP)

```
TestServer.exe udp 9001
TestClient.exe udp 127.0.0.1 9001
DllInjector.exe TestClient.exe HookDll.dll
```

В логе будут записи `RECVFROM` и `SENDTO` с адресом удалённой стороны.

---

## 6. Пример лога

```
=== Hook session started: 2024-01-15 12:34:55.001 ===

hooks_install: all 6 hooks active (recv/send/recvfrom/sendto/WSARecv/WSASend)

[2024-01-15 12:34:56.123] SEND  sock=320  peer=127.0.0.1:9000  bytes=12  flags=0x0000
  0000: 48 65 6C 6C 6F 2C 20 77  6F 72 6C 64              Hello, world

[2024-01-15 12:34:56.201] RECV  sock=320  peer=127.0.0.1:9000  bytes=12  flags=0x0000
  0000: 48 65 6C 6C 6F 2C 20 77  6F 72 6C 64              Hello, world
```

---

## 7. Сверка с Wireshark

1. Запустить Wireshark, выбрать loopback-интерфейс (`\Device\NPF_Loopback`)
2. Фильтр: `tcp.port == 9000`
3. Сравнить содержимое TCP-сегментов с hex-дампом в `hook_traffic.log`

**Ожидаемый результат:** данные совпадают — потому что на тестовом echo-сервере нет TLS.  
Если попробовать на HTTPS-приложении: в `recv`-хуке будут видны зашифрованные TLS Record Layer данные, а в Wireshark — те же зашифрованные байты.

---

## Частые проблемы

| Проблема | Причина | Решение |
|---|---|---|
| `CreateRemoteThread` → ошибка 5 | Нет прав | Запустить инжектор от администратора |
| DLL загружается, но хуки не работают | Разрядность: 32 vs 64 бит | Собрать всё в одной конфигурации |
| `hook_traffic.log` не создаётся | Нет прав на запись | Запустить клиент от имени текущего пользователя, не admin |
| `LoadLibrary returned NULL` | Неверный путь к DLL | Использовать абсолютный путь, без пробелов |
