# ВышBuild

## Архитектура

- store - хранит артефакты и факты сдачи. Своя SQLite-база, файлы в /data/artifacts.
- analyze - получает файл из Store, делает эвристическую проверку, хранит build report. Своя SQLite-база.
- gateway - единая точка входа. Сам не хранит данные, синхронно вызывает Store и Analyze.

Почему так: у Store и Analyze разные обязанности и разные базы. Gateway только маршрутизирует и собирает сценарий.

## Сценарий сдачи

1. Клиент: POST /api/submissions multipart: student, assignment_id, file.
2. Gateway вызывает POST /internal/artifacts у Store, передаёт файл телом запроса.
3. Store сохраняет файл, пишет запись в свою БД, возвращает submission_id и artifact_id.
4. Gateway вызывает POST /internal/analyze у Analyze.
5. Analyze скачивает файл из Store через GET /internal/artifacts/{artifact_id}/content.
6. Analyze проверяет файл, сохраняет отчёт и возвращает его Gateway.
7. Gateway отдаёт клиенту submission_id, artifact_id, report.

## Ошибки

- Store недоступен: Gateway возвращает 502 с JSON {"error":"store service unavailable"}.
- Analyze недоступен: Gateway возвращает 502 с понятным текстом.
- Analyze не смог получить файл из Store: возвращает 502.
- Файл не найден: 404.

## Эвристика "сборки"

Полноценная компиляция не запускается. Проверяется:

- файл не пустой;
- .zip: есть PK-сигнатура и размер не меньше 22 байт;
- .c/.cpp/.cc/.cxx: есть int main или void main;
- .py: есть def, class или if __name__;
- .java: есть class или public static void main;
- .js/.ts: есть function, => или console.log;
- .go: есть package и func main;
- .rs: есть fn main;
- .md/.txt: считается "только документация", красный статус;
- остальные непустые файлы: зелёный статус с предупреждением в details.

Это сознательно простая эвристика: задание разрешает не компилировать произвольный код.

## Пример запуска

``` 
docker compose up --build -d 
```

```
echo 'int main() { return 0; }' > test.cpp
```

```
curl -X POST "http://localhost:8080/api/submissions?student=ivanov&assignment_id=dz1" -F "file=@test.cpp"
```

```
curl -s http://localhost:8080/api/assignments/dz1/reports | python3 -m json.tool
```


