# PC Monitor

Приложение показывает загрузку CPU, RAM, диска и список процессов в браузере.

Данные обновляются раз в секунду через HTTP-запрос к `/api/stats`.

## Сборка

```bash
sudo apt update
sudo apt install -y build-essential cmake git nodejs npm

cd backend
cmake -B cmake-build
cmake --build cmake-build
cd ..

cd frontend
npm install
npx tsc
cd ..
```

## Запуск

Запуск из корня проекта:

```bash
./backend/cmake-build/pc-monitor
```

Открыть в браузере:

```text
http://127.0.0.1:8080
```
