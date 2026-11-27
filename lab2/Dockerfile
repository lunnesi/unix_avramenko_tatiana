
# Блок 1. Выбираем базовый образ Linux.
FROM debian:bookworm-slim

# Блок 2. Устанавливаем util-linux, содержащий команду flock.
RUN apt-get update && apt-get install -y --no-install-recommends util-linux && rm -rf /var/lib/apt/lists/*

# Блок 3. Создаем рабочий каталог внутри образа.
WORKDIR /app

# Копируем Shell-скрипт внутрь образа.
COPY worker.sh /app/worker.sh

# Даем скрипту право на выполнение и создаем папку общего хранилища.
RUN chmod +x /app/worker.sh && mkdir -p /shared

# Устанавливаем путь к общей папке через переменную окружения.
ENV DATA_DIR=/shared

# Указываем команду, которая запускается при старте контейнера.
CMD ["/app/worker.sh"]
