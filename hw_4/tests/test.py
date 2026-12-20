import json
import os
import subprocess
import time
import uuid
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
from urllib.error import HTTPError, URLError
from urllib.request import Request, urlopen


project = "market-test-" + uuid.uuid4().hex[:10]


def compose(*args):
    return subprocess.check_output(
        ["docker", "compose", "-p", project, *args],
        cwd=Path(__file__).resolve().parents[1],
        env=dict(os.environ, GATEWAY_PORT="127.0.0.1:0"),
        encoding="utf-8"
    ).strip()


def redis(*args):
    return compose("exec", "-T", "broker", "redis-cli", *args)


def api(path, body=None, user=1, status=200):
    data = json.dumps(body).encode() if body is not None else None
    request = Request(f"http://{address}/{path}?user_id={user}", data,
                      {"Content-Type": "application/json"})
    try:
        response = urlopen(request, timeout=5)
    except HTTPError as error:
        response = error
    with response:
        if response.status in (502, 503, 504):
            raise URLError(response.status)
        assert response.status == status, (path, response.status, response.read())
        return json.load(response)


def waitFor(check):
    for _ in range(100):
        try:
            if check():
                return
        except (URLError, TimeoutError):
            pass
        time.sleep(0.1)
    raise TimeoutError("Expected state was not reached")


def order(amount):
    result = api("orders", {"amount": amount}, status=201)
    assert result["status"] == "NEW"
    return result["id"]


def testPayments():
    api("accounts", {}, status=201)
    api("accounts", {}, status=409)
    api("accounts/top-up", {"amount": 100})
    for amount in [0, -1, True, 1.5, 2**63]:
        api("orders", {"amount": amount}, status=400)

    for stream in ["payment_requests", "payment_results"]:
        redis("XADD", stream, "*", "payload", "{}")
    redis("XADD", "payment_requests", "*", "payload",
          '{"order_id":999,"user_id":1.5,"amount":1}')

    with ThreadPoolExecutor(12) as pool:
        ids = list(pool.map(order, [10] * 40))
    waitFor(lambda: all(o["status"] != "NEW" for o in api("orders")))
    orders = api("orders")
    assert sorted(ids) == sorted(o["id"] for o in orders)
    assert sum(o["status"] == "FINISHED" for o in orders) == 10
    assert sum(o["status"] == "CANCELLED" for o in orders) == 30
    assert api("accounts/balance")["balance"] == 0
    assert redis("XLEN", "payment_requests:invalid") == "2"
    assert redis("XLEN", "payment_results:invalid") == "1"
    api(f"orders/{ids[0]}/status", user=2, status=404)

    api("accounts/top-up", {"amount": 100})
    for status in ["FINISHED", "CANCELLED"]:
        orderId = next(o["id"] for o in orders if o["status"] == status)
        event = {"order_id": orderId, "user_id": 1, "amount": 10}
        redis("XADD", "payment_requests", "*", "payload", json.dumps(event))
    last = order(1)
    waitFor(lambda: api(f"orders/{last}/status")["status"] == "FINISHED")
    assert api("accounts/balance")["balance"] == 99

    compose("stop", "broker")
    pending = order(99)
    assert api(f"orders/{pending}/status")["status"] == "NEW"
    compose("restart", "-t", "1", "orders")
    compose("start", "broker")
    waitFor(lambda: api(f"orders/{pending}/status")["status"] == "FINISHED")
    assert api("accounts/balance")["balance"] == 0


if __name__ == "__main__":
    try:
        compose("up", "-d", "--build")
        address = compose("port", "gateway", "80")
        waitFor(lambda: api("orders") == [])
        testPayments()
        print("OK")
    finally:
        compose("down", "-v", "--rmi", "local", "-t", "1")
