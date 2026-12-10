import json
import os
import uuid

import redis
from fastapi import FastAPI, HTTPException
from pydantic import BaseModel

r = redis.Redis(host=os.getenv("REDIS_HOST", "redis"), port=6379, decode_responses=True)
app = FastAPI(title="Text processing service")
QUEUE = "tasks"

class Task(BaseModel):
    text: str

@app.get("/")
def root():
    return {"service": "text-processing", "status": "running"}

@app.post("/tasks")
def create_task(task: Task):
    task_id = str(uuid.uuid4())
    try:
        r.hset(f"result:{task_id}", mapping={"status": "queued"})
        r.lpush(QUEUE, json.dumps({"id": task_id, "text": task.text}, ensure_ascii=False))
    except redis.RedisError as exc:
        raise HTTPException(status_code=503, detail="Broker unavailable") from exc
    return {"task_id": task_id, "status": "queued"}

@app.get("/tasks/{task_id}")
def get_task(task_id: str):
    data = r.hgetall(f"result:{task_id}")
    if not data:
        raise HTTPException(status_code=404, detail="Task not found")
    if "result" in data:
        data["result"] = json.loads(data["result"])
    return {"task_id": task_id, **data}
