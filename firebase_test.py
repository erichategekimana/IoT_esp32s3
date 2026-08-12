#!/usr/bin/env python3
"""
firebase_test.py  —  E-Mboni Firebase connectivity diagnostic
==============================================================
Tests your Firebase project credentials and RTDB rules
COMPLETELY INDEPENDENT of the Arduino library.

Run: python3 firebase_test.py
"""

import json
import urllib.request
import urllib.error
import urllib.parse

# ── Paste your values from firebase_config.h ──────────────────────────────────
API_KEY      = "AIzaSyDHklb6s1d8q3vdNTW3unXjXdIZa9PJqFg"
DATABASE_URL = "https://esp32s3-a8768-default-rtdb.firebaseio.com"
# ─────────────────────────────────────────────────────────────────────────────

PASS = "✅ PASS"
FAIL = "❌ FAIL"
WARN = "⚠️  WARN"

def http_get(url):
    try:
        with urllib.request.urlopen(url, timeout=8) as r:
            return r.status, r.read().decode()
    except urllib.error.HTTPError as e:
        return e.code, e.read().decode()
    except Exception as e:
        return 0, str(e)

def http_put(url, data: dict):
    payload = json.dumps(data).encode()
    req = urllib.request.Request(url, data=payload, method="PUT",
                                 headers={"Content-Type": "application/json"})
    try:
        with urllib.request.urlopen(req, timeout=8) as r:
            return r.status, r.read().decode()
    except urllib.error.HTTPError as e:
        return e.code, e.read().decode()
    except Exception as e:
        return 0, str(e)

def http_post(url, data: dict):
    payload = json.dumps(data).encode()
    req = urllib.request.Request(url, data=payload, method="POST",
                                 headers={"Content-Type": "application/json"})
    try:
        with urllib.request.urlopen(req, timeout=8) as r:
            return r.status, r.read().decode()
    except urllib.error.HTTPError as e:
        return e.code, e.read().decode()
    except Exception as e:
        return 0, str(e)

# ─────────────────────────────────────────────────────────────────────────────
print("=" * 60)
print("  E-Mboni Firebase Connectivity Diagnostic")
print("=" * 60)

# ── TEST 1: Database URL reachable (public GET, no auth) ─────────────────────
print("\n[1] Testing database URL reachability (unauthenticated GET)...")
status, body = http_get(f"{DATABASE_URL}/.json")
if status == 200:
    print(f"  {PASS} Database is reachable AND public read is allowed.")
    print(f"       Response: {body[:120]}")
elif status == 401:
    print(f"  {WARN} Database reachable but requires auth to read (401).")
    print(f"       This is expected if your rules require authentication.")
elif status == 403:
    print(f"  {WARN} Database reachable but read is forbidden (403).")
    print(f"       Check your Firebase Realtime Database rules → allow read.")
elif status == 0:
    print(f"  {FAIL} Cannot reach database URL at all.")
    print(f"       Error: {body}")
    print(f"       → Check DATABASE_URL is correct and internet is up.")
else:
    print(f"  {WARN} Unexpected HTTP {status}: {body[:200]}")

# ── TEST 2: Anonymous sign-in via Identity Toolkit ────────────────────────────
print("\n[2] Testing API key via anonymous sign-in (Identity Toolkit)...")
anon_url = (f"https://identitytoolkit.googleapis.com/v1/"
            f"accounts:signUp?key={API_KEY}")
status2, body2 = http_post(anon_url, {"returnSecureToken": True})
id_token = None
if status2 == 200:
    resp = json.loads(body2)
    id_token = resp.get("idToken")
    print(f"  {PASS} API key accepted. Anonymous token obtained.")
    print(f"       UID: {resp.get('localId', 'n/a')}")
elif status2 == 400:
    resp = json.loads(body2) if body2 else {}
    err = resp.get("error", {})
    print(f"  {FAIL} API key rejected (HTTP 400).")
    print(f"       Error code   : {err.get('code')}")
    print(f"       Error message: {err.get('message')}")
    if "OPERATION_NOT_ALLOWED" in str(err.get("message", "")):
        print("       → Anonymous sign-in is DISABLED in Firebase Console.")
        print("         Fix: Authentication → Sign-in method → Anonymous → Enable")
    elif "API_KEY_INVALID" in str(err.get("message", "")):
        print("       → The API key is wrong. Copy it again from:")
        print("         Firebase Console → Project Settings → General → Web API Key")
else:
    print(f"  {FAIL} Unexpected response {status2}: {body2[:300]}")

# ── TEST 3: Authenticated write to RTDB ──────────────────────────────────────
if id_token:
    print("\n[3] Testing authenticated write to /emboni/diag ...")
    write_url = f"{DATABASE_URL}/emboni/diag.json?auth={id_token}"
    status3, body3 = http_put(write_url, {"status": "diag_ok", "source": "python_test"})
    if status3 == 200:
        print(f"  {PASS} Write succeeded → RTDB rules allow authenticated writes.")
    elif status3 == 403:
        print(f"  {FAIL} Write forbidden (403).")
        print(f"       Your database rules don't allow writes even with auth.")
        print(f"       Fix: Realtime Database → Rules → set write rule to true")
    else:
        print(f"  {WARN} HTTP {status3}: {body3[:200]}")

    # ── TEST 4: Authenticated read back ──────────────────────────────────────
    print("\n[4] Testing authenticated read back from /emboni/diag ...")
    read_url = f"{DATABASE_URL}/emboni/diag.json?auth={id_token}"
    status4, body4 = http_get(read_url)
    if status4 == 200:
        print(f"  {PASS} Read succeeded. Value: {body4}")
    elif status4 == 403:
        print(f"  {FAIL} Read forbidden (403). Check database rules.")
    else:
        print(f"  {WARN} HTTP {status4}: {body4[:200]}")
else:
    print("\n[3] Skipping write test — no auth token available.")
    print("[4] Skipping read test  — no auth token available.")

# ── SUMMARY ───────────────────────────────────────────────────────────────────
print("\n" + "=" * 60)
print("  ACTION GUIDE")
print("=" * 60)
print("""
If Test 1 passed  → your database URL is correct.
If Test 2 failed  → your API key is wrong OR Anonymous sign-in
                    is disabled in Firebase Console.
If Test 3/4 failed→ your Realtime Database rules are too strict.

Quickest fix for testing — set RTDB rules to open (dev only!):
  Firebase Console → Realtime Database → Rules → Publish:
  {
    "rules": {
      ".read":  true,
      ".write": true
    }
  }

For production, use authenticated rules instead:
  {
    "rules": {
      ".read":  "auth != null",
      ".write": "auth != null"
    }
  }
  AND enable Anonymous sign-in in:
  Firebase Console → Authentication → Sign-in method → Anonymous
""")
