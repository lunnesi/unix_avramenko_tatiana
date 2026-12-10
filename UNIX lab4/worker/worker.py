import json
import os
import re
import socket
import time
from collections import Counter

import redis

r = redis.Redis(host=os.getenv("REDIS_HOST", "redis"), port=6379, decode_responses=True)
WORKER_NAME = socket.gethostname()

while True:
    try:
        item = r.brpop("tasks", timeout=5)
        if item is None:
            continue
        _, raw = item
        task = json.loads(raw)
        text = task["text"]
        words = re.findall(r"[^\W_]+", text.casefold(), flags=re.UNICODE)
        result = {
            "characters": len(text),
            "words": len(words),
            "unique_words": len(set(words)),
            "top_words": Counter(words).most_common(5),
        }
        r.hset(f"result:{task['id']}", mapping={
            "status": "done",
            "worker": WORKER_NAME,
            "result": json.dumps(result, ensure_ascii=False),
        })
        print(f"Worker {WORKER_NAME} processed task {task['id']}", flush=True)
    except redis.RedisError:
        print("Redis unavailable; retrying", flush=True)
        time.sleep(2)
    except Exception as exc:
        print(f"Task processing error: {exc}", flush=True)
