# Project #48 — recv/send Hook (Process Traffic Logger)

Инъецируемая DLL, перехватывающая `recv`, `send`, `recvfrom`, `sendto` из `ws2_32.dll` и логирующая трафик процесса с hex+ASCII дампом.

## Структура проекта

```
project48-recv-send-hook/
├── HookDll/           # Основная инъецируемая DLL (хуки + логирование)
│   ├── HookDll.vcxproj
│   ├── dllmain.cpp
│   ├── hooks.h / hooks.cpp
│   ├── hexdump.h / hexdump.cpp
│   └── logger.h / logger.cpp
├── DllInjector/       # Injector-утилита (CreateRemoteThread)
│   ├── DllInjector.vcxproj
│   └── main.cpp
├── TestServer/        # Echo-сервер (TCP + UDP)
│   ├── TestServer.vcxproj
│   └── main.cpp
├── TestClient/        # Тестовый клиент (TCP + UDP)
│   ├── TestClient.vcxproj
│   └── main.cpp
├── MinHook/           # MinHook (submodule или копия)
│   └── include/MinHook.h
├── Project48.sln
└── README.md
```

## Зависимости

- **Visual Studio 2019/2022** (Desktop C++)
- **MinHook** — https://github.com/TsudaKageyu/minhook  
  Клонировать как submodule: `git submodule add https://github.com/TsudaKageyu/minhook MinHook`
- **Wireshark** — для перекрёстной сверки (опционально)

## Быстрый старт

### 1. Клонировать + submodule

```bash
git clone https://github.com/<you>/project48-recv-send-hook.git
cd project48-recv-send-hook
git submodule update --init --recursive
```

### 2. Собрать в Visual Studio

Открыть `Project48.sln`, выбрать конфигурацию **Release x64**, собрать всё решение.

### 3. Запустить тест

```
# Терминал 1 — эхо-сервер
TestServer.exe tcp 9000

# Терминал 2 — инжектировать DLL в клиент при запуске, затем запустить клиент
DllInjector.exe TestClient.exe HookDll.dll
# или сначала запустить клиент, получить PID, потом:
DllInjector.exe <PID> HookDll.dll

# Терминал 3 — клиент
TestClient.exe tcp 127.0.0.1 9000
```

Лог появится в `hook_traffic.log` рядом с процессом.

### 4. UDP тест

```
TestServer.exe udp 9001
TestClient.exe udp 127.0.0.1 9001
```

## Что логируется

```
[2024-01-15 12:34:56.123] RECV  sock=320  peer=127.0.0.1:9000  ret=13  flags=0x0000
0000: 48 65 6C 6C 6F 2C 20 77  6F 72 6C 64 21        Hello, world!

[2024-01-15 12:34:56.124] SEND  sock=320  peer=127.0.0.1:9000  len=13  ret=13  flags=0x0000
0000: 48 65 6C 6C 6F 2C 20 77  6F 72 6C 64 21        Hello, world!
```

## Контрольные вопросы (для защиты)

**1. Чем хук recv/send отличается от пакетного sniffer-а (Npcap)?**  
Npcap перехватывает пакеты на уровне сетевого интерфейса — видит весь трафик, включая заголовки IP/TCP, но видит зашифрованные TLS-данные. Хук `recv/send` работает в userspace процесса: данные уже извлечены из системного буфера ядра, TLS-трафик при этом виден *после* расшифровки приложением (если хукать на уровне приложения до SSPI). Хук ограничен одним процессом; Npcap — видит весь интерфейс.

**2. Что видно при TLS на уровне recv?**  
Если приложение использует Schannel/SSPI, то `recv` возвращает *зашифрованные* TLS-записи (TLS Record Layer). Расшифровка происходит внутри `DecryptMessage`/SSL_read — выше по стеку. Чтобы видеть открытый текст — нужно хукать уже `SSL_read` (OpenSSL) или `DecryptMessage` (Schannel).

**3. Что такое WSARecv и overlapped I/O?**  
`WSARecv` — расширенная версия с поддержкой overlapped (асинхронного) ввода-вывода через `WSAOVERLAPPED` и completion routines / IOCP. Данные становятся доступны не при возврате функции, а в callback-е (`lpCompletionRoutine`) или через `GetQueuedCompletionStatus`. В хуке нужно оборачивать callback, а не сам возврат из `WSARecv`.

**4. getpeername внутри хука recv?**  
`getpeername(sock, &addr, &addrlen)` возвращает адрес удалённой стороны для *подключённого* сокета (TCP после `connect`/`accept`). Для UDP-сокета без `connect` — вернёт ошибку; адрес партнёра берётся из параметра `from` в `recvfrom`.

**5. Зачем сохранять flags?**  
`MSG_PEEK` — данные читаются но не изымаются из буфера (следующий `recv` вернёт то же самое). `MSG_OOB` — out-of-band данные. Без логирования флагов один и тот же буфер может быть залогирован дважды (peek + реальное чтение), что введёт в заблуждение при анализе.

**6. Потоковые проблемы при логировании?**  
Несколько потоков могут одновременно вызывать `recv` → гонка при записи в лог-файл. Решение: `CRITICAL_SECTION` или `std::mutex` вокруг операций записи, либо очередь + отдельный поток-писатель (lock-free MPSC queue).

## Этичность

Проект предназначен **только** для собственных тестовых приложений. Перехват трафика чужих процессов без разрешения незаконен.
