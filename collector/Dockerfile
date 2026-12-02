FROM python:3.12-slim
RUN pip install --no-cache-dir "paho-mqtt>=2.0,<3"
WORKDIR /app
COPY db.py collector.py export.py ./
ENV DB_PATH=/data/telemetry.db PYTHONUNBUFFERED=1
VOLUME /data
CMD ["python", "collector.py"]
