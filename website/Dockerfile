# ==============================================================================
# SMART POWER METER IoT - DOCKERFILE (Multi-stage: Vue 3 + FastAPI)
# ==============================================================================

# ---------- Stage 1: Build Frontend (Vue 3 + Vite + PWA) ----------
FROM node:22-alpine AS frontend-builder
WORKDIR /frontend

COPY frontend/package.json frontend/package-lock.json ./
RUN npm install

COPY frontend/ ./
RUN npm run build

# ---------- Stage 2: Backend (FastAPI + Uvicorn) ----------
FROM python:3.11-slim

ENV PYTHONDONTWRITEBYTECODE=1 \
    PYTHONUNBUFFERED=1 \
    TZ=Asia/Makassar \
    PORT=7080

RUN apt-get update && \
    apt-get install -y --no-install-recommends tzdata && \
    ln -snf /usr/share/zoneinfo/$TZ /etc/localtime && \
    dpkg-reconfigure -f noninteractive tzdata && \
    rm -rf /var/lib/apt/lists/*

RUN groupadd -g 1000 appuser && \
    useradd -u 1000 -g appuser -m -s /bin/bash appuser

WORKDIR /app

COPY backend/requirements.txt .
RUN pip install --no-cache-dir -r requirements.txt

RUN mkdir -p /app/data && chown -R appuser:appuser /app && chmod -R 777 /app/data

# Backend source code
COPY --chown=appuser:appuser backend/main.py backend/recommender_engine.py backend/whatsapp_notifier.py backend/energy_analytics.py ./

# Built Vue SPA static assets
COPY --from=frontend-builder --chown=appuser:appuser /frontend/dist ./dist

EXPOSE 7080

HEALTHCHECK --interval=30s --timeout=5s --start-period=10s --retries=3 \
    CMD python -c "import urllib.request; urllib.request.urlopen('http://localhost:7080/docs')" || exit 1

CMD ["uvicorn", "main:app", "--host", "0.0.0.0", "--port", "7080"]
