#!/usr/bin/env python3
"""App Store Connect helpers for the TestFlight workflow.

Reads ASC_KEY_ID, ASC_ISSUER_ID, and ASC_KEY_PATH from the environment.
Never prints the private key, the token, or certificate/profile bytes.
"""

import base64
import json
import os
import subprocess
import sys
import time
import urllib.error
import urllib.parse
import urllib.request

API = "https://api.appstoreconnect.apple.com"


def b64url(raw):
    return base64.urlsafe_b64encode(raw).rstrip(b"=")


def der_ecdsa_to_raw(sig):
    if sig[0] != 0x30:
        raise SystemExit("openssl signature was not DER")
    i = 2

    def read_int(buf, i):
        if buf[i] != 0x02:
            raise SystemExit("openssl signature was not DER")
        ln = buf[i + 1]
        i += 2
        if ln & 0x80:
            n = ln & 0x7F
            ln = int.from_bytes(buf[i : i + n], "big")
            i += n
        val = buf[i : i + ln]
        return val, i + ln

    r, i = read_int(sig, i)
    s, i = read_int(sig, i)
    return r[-32:].rjust(32, b"\x00") + s[-32:].rjust(32, b"\x00")


def make_jwt():
    key_id = os.environ["ASC_KEY_ID"]
    issuer = os.environ["ASC_ISSUER_ID"]
    key_path = os.environ["ASC_KEY_PATH"]
    header = b64url(
        json.dumps({"alg": "ES256", "kid": key_id, "typ": "JWT"}, separators=(",", ":")).encode()
    )
    now = int(time.time())
    payload = b64url(
        json.dumps(
            {"iss": issuer, "iat": now, "exp": now + 600, "aud": "appstoreconnect-v1"},
            separators=(",", ":"),
        ).encode()
    )
    signing_input = header + b"." + payload
    der = subprocess.check_output(
        ["openssl", "dgst", "-sha256", "-sign", key_path], input=signing_input
    )
    return (signing_input + b"." + b64url(der_ecdsa_to_raw(der))).decode()


def api_error_text(raw):
    """Short error text from an API body. Does not include credentials."""
    try:
        body = json.loads(raw.decode())
    except Exception:
        return "unreadable response"
    parts = []
    for err in (body.get("errors") or [])[:3]:
        parts.append(
            "%s %s" % (err.get("code") or err.get("status") or "", err.get("detail") or err.get("title") or "")
        )
    return "; ".join(p.strip() for p in parts if p.strip()) or "no error detail"


def request(method, path, body=None, accept="application/json"):
    token = make_jwt()
    data = None if body is None else json.dumps(body).encode()
    url = path if path.startswith("https://") else API + path
    req = urllib.request.Request(url, data=data, method=method)
    req.add_header("Authorization", "Bearer " + token)
    req.add_header("Accept", accept)
    if data is not None:
        req.add_header("Content-Type", "application/json")
    try:
        with urllib.request.urlopen(req) as resp:
            raw = resp.read()
            return resp.status, raw
    except urllib.error.HTTPError as err:
        raw = err.read()
        return err.code, raw


def team_id():
    status, raw = request("GET", "/v1/bundleIds?filter[identifier]=com.blamsoft.ZeroChorus&limit=1")
    if status != 200:
        sys.stderr.write("bundle id lookup failed: HTTP %s\n" % status)
        return 1
    data = json.loads(raw.decode())
    items = data.get("data") or []
    if not items:
        sys.stderr.write("bundle id com.blamsoft.ZeroChorus was not returned\n")
        return 1
    seed = (items[0].get("attributes") or {}).get("seedId")
    if not seed:
        sys.stderr.write("bundle id response had no seedId\n")
        return 1
    sys.stdout.write(seed + "\n")
    return 0


# Apple Distribution certificate whose private key is in IOS_DIST_P12_BASE64.
# Do not create, replace, or revoke certificates. Do not use J223UHC78P.
IOS_DISTRIBUTION_CERT_ID = "3YV6Y99BS6"

# iOS App Store Connect app 1056863629 (com.blamsoft.ZeroChorus).
# Bundle id resource ids are looked up by identifier. Do not reuse another
# app's ids, and do not delete another app's profiles.
IOS_ASC_APP_ID = "1056863629"


def bundle_resource_id(identifier):
    """Return the bundleIds resource id for an exact identifier.

    filter[identifier] is a prefix match and limit=1, so asking for
    com.blamsoft.ZeroChorusMac can return com.blamsoft.ZeroChorusMac.AppExtension.
    Walk the list and compare the identifier string.
    """
    path = "/v1/bundleIds?limit=200"
    seen = 0
    nearby = []
    while path:
        status, raw = request("GET", path)
        if status == 403:
            return 403, None
        if status != 200:
            sys.stderr.write(
                "bundle id lookup failed for %s: HTTP %s %s\n" % (identifier, status, api_error_text(raw))
            )
            return status, None
        body = json.loads(raw.decode())
        items = body.get("data") or []
        seen += len(items)
        for item in items:
            got = (item.get("attributes") or {}).get("identifier") or ""
            if got == identifier:
                return 200, item["id"]
            if got.startswith("com.blamsoft.ZeroChorus") and len(nearby) < 12:
                platform = (item.get("attributes") or {}).get("platform") or ""
                nearby.append("%s (%s)" % (got, platform))
        next_link = (body.get("links") or {}).get("next") or ""
        if next_link.startswith(API):
            path = next_link[len(API) :]
        else:
            path = None
        if seen > 2000:
            break
    sys.stderr.write("bundle id %s was not found\n" % identifier)
    if nearby:
        sys.stderr.write("nearby bundle ids: %s\n" % "; ".join(nearby))
    return 404, None


def profile_body(name, bundle_id, cert_id):
    return {
        "data": {
            "type": "profiles",
            "attributes": {"name": name, "profileType": "IOS_APP_STORE"},
            "relationships": {
                "bundleId": {"data": {"type": "bundleIds", "id": bundle_id}},
                "certificates": {"data": [{"type": "certificates", "id": cert_id}]},
            },
        }
    }


def delete_profile_id(profile_id):
    """Delete one provisioning profile. Does not revoke a certificate."""
    status, _ = request("DELETE", "/v1/profiles/%s" % profile_id)
    if status in (200, 202, 204):
        sys.stderr.write(
            "removed provisioning profile %s. No certificate was revoked.\n" % profile_id
        )
        return 0
    if status == 404:
        sys.stderr.write("provisioning profile %s was already gone\n" % profile_id)
        return 0
    if status == 403:
        sys.stderr.write("profile delete forbidden: HTTP 403\n")
        return 3
    sys.stderr.write("profile delete failed for %s: HTTP %s\n" % (profile_id, status))
    return 1


def delete_profile_named(name):
    """Delete provisioning profiles with this exact name. Does not revoke a certificate."""
    status, raw = request(
        "GET", "/v1/profiles?filter[name]=%s&limit=10" % urllib.parse.quote(name)
    )
    if status == 403:
        return 403
    if status != 200:
        sys.stderr.write("profile lookup failed for %s: HTTP %s\n" % (name, status))
        return status
    for item in json.loads(raw.decode()).get("data") or []:
        if (item.get("attributes") or {}).get("name") != name:
            continue
        deleted = delete_profile_id(item["id"])
        if deleted != 0:
            return deleted
    return 0


def distribution_cert_ready(cert_id):
    """Confirm the signing certificate exists. Does not create or revoke one."""
    status, raw = request("GET", "/v1/certificates/%s" % cert_id)
    if status != 200:
        sys.stderr.write("certificate %s lookup failed: HTTP %s\n" % (cert_id, status))
        return False
    attrs = (json.loads(raw.decode()).get("data") or {}).get("attributes") or {}
    if attrs.get("certificateType") != "DISTRIBUTION":
        sys.stderr.write("certificate %s is not an Apple Distribution certificate\n" % cert_id)
        return False
    sys.stderr.write("using Apple Distribution certificate %s\n" % cert_id)
    return True


def refresh_ios_profiles(out_dir):
    """Replace the iOS App Store profiles so they include 3YV6Y99BS6.

    Refreshes only the Zero Chorus profiles. Does not create or revoke
    certificates, and does not delete another app's profiles.
    """
    cert_id = IOS_DISTRIBUTION_CERT_ID
    if not distribution_cert_ready(cert_id):
        return 1
    specs = [
        ("com.blamsoft.ZeroChorus", "Zero Chorus", "Zero Chorus App Store", "app.mobileprovision", "IOS"),
        (
            "com.blamsoft.ZeroChorus.AppExtension",
            "Zero Chorus App Extension",
            "Zero Chorus Extension App Store",
            "extension.mobileprovision",
            "IOS",
        ),
    ]
    os.makedirs(out_dir, exist_ok=True)
    for identifier, bundle_name, name, filename, platform in specs:
        status, bid = ensure_bundle_id(identifier, bundle_name, platform)
        if status == 403:
            sys.stderr.write("bundle id lookup forbidden for %s: HTTP 403\n" % identifier)
            return 3
        if status != 200 or not bid:
            return 1
        deleted = delete_profile_named(name)
        if deleted != 0:
            return deleted
        status = 200
        if status == 403:
            sys.stderr.write("profile create forbidden: HTTP 403\n")
            return 3
        if bid is None:
            return 1
        status, raw = request("POST", "/v1/profiles", profile_body(name, bid, cert_id))
        if status == 403:
            sys.stderr.write("profile create forbidden: HTTP 403\n")
            return 3
        if status not in (200, 201):
            sys.stderr.write("profile create failed for %s: HTTP %s\n" % (identifier, status))
            return 1
        content = json.loads(raw.decode())["data"]["attributes"]["profileContent"]
        open(os.path.join(out_dir, filename), "wb").write(base64.b64decode(content))
        sys.stderr.write("created App Store profile for %s using %s\n" % (identifier, cert_id))
    return 0


def ensure_bundle_id(identifier, name, platform):
    status, bid = bundle_resource_id(identifier)
    if status == 200:
        return 200, bid
    if status == 403:
        return 403, None
    if status not in (404, 200):
        return status, None
    status, raw = request(
        "POST",
        "/v1/bundleIds",
        {
            "data": {
                "type": "bundleIds",
                "attributes": {
                    "identifier": identifier,
                    "name": name,
                    "platform": platform,
                },
            }
        },
    )
    if status == 403:
        sys.stderr.write("bundle id create forbidden for %s: HTTP 403\n" % identifier)
        return 403, None
    if status == 409:
        sys.stderr.write(
            "bundle id create conflict for %s: %s\n" % (identifier, api_error_text(raw))
        )
        status, bid = bundle_resource_id(identifier)
        return status, bid
    if status not in (200, 201):
        sys.stderr.write(
            "bundle id create failed for %s: HTTP %s %s\n" % (identifier, status, api_error_text(raw))
        )
        return status, None
    return 200, json.loads(raw.decode())["data"]["id"]


def mac_prereq():
    """Look up the Mac app record. Never create it.

    Prints the Apple ID on stdout. MAC_ASC_APP_ID, when set, must match that id.
    """
    status, raw = request("GET", "/v1/apps?filter[bundleId]=com.blamsoft.ZeroChorusMac&limit=1")
    if status == 403:
        sys.stderr.write("app lookup forbidden: HTTP 403\n")
        return 3
    if status != 200:
        sys.stderr.write("app lookup failed: HTTP %s\n" % status)
        return 1
    items = json.loads(raw.decode()).get("data") or []
    if not items:
        sys.stderr.write(
            "No App Store Connect app record for com.blamsoft.ZeroChorusMac. Not creating one.\n"
        )
        return 2
    app_id = items[0].get("id") or ""
    expected = os.environ.get("MAC_ASC_APP_ID", "").strip()
    if expected and app_id != expected:
        sys.stderr.write(
            "com.blamsoft.ZeroChorusMac resolved to %s, expected %s\n" % (app_id, expected)
        )
        return 1
    sys.stderr.write("Mac app record %s\n" % app_id)
    sys.stdout.write(app_id + "\n")
    return 0


def mac_profile_body(name, bundle_id, cert_id):
    return {
        "data": {
            "type": "profiles",
            "attributes": {"name": name, "profileType": "MAC_APP_STORE"},
            "relationships": {
                "bundleId": {"data": {"type": "bundleIds", "id": bundle_id}},
                "certificates": {"data": [{"type": "certificates", "id": cert_id}]},
            },
        }
    }


def mac_installer_certs():
    """List Mac Installer Distribution certificates. Never creates or revokes one."""
    status, raw = request(
        "GET", "/v1/certificates?filter[certificateType]=MAC_INSTALLER_DISTRIBUTION&limit=10"
    )
    if status == 403:
        sys.stderr.write("installer certificate lookup forbidden: HTTP 403\n")
        return 3
    if status != 200:
        sys.stderr.write("installer certificate lookup failed: HTTP %s\n" % status)
        return 1
    items = json.loads(raw.decode()).get("data") or []
    if not items:
        sys.stderr.write(
            "No Mac Installer Distribution certificate on the team. Not creating one.\n"
        )
        return 2
    for item in items:
        attrs = item.get("attributes") or {}
        sys.stderr.write(
            "Mac Installer Distribution certificate %s expires %s\n"
            % (item.get("id"), attrs.get("expirationDate") or "unknown")
        )
        sys.stdout.write(item.get("id", "") + "\n")
    return 0


def refresh_mac_profiles(out_dir):
    """Create Mac App Store profiles for the app and extension using 3YV6Y99BS6.

    Does not create or revoke certificates.
    """
    cert_id = IOS_DISTRIBUTION_CERT_ID
    if not distribution_cert_ready(cert_id):
        return 1
    specs = [
        ("com.blamsoft.ZeroChorusMac", "Zero Chorus Mac", "Zero Chorus Mac App Store", "app.provisionprofile", "MAC_OS"),
        (
            "com.blamsoft.ZeroChorusMac.AppExtension",
            "Zero Chorus Mac Extension",
            "Zero Chorus Mac Extension App Store",
            "extension.provisionprofile",
            "MAC_OS",
        ),
    ]
    os.makedirs(out_dir, exist_ok=True)
    for identifier, bundle_name, name, filename, platform in specs:
        status, bid = ensure_bundle_id(identifier, bundle_name, platform)
        if status == 403:
            sys.stderr.write("bundle id lookup forbidden for %s: HTTP 403\n" % identifier)
            return 3
        if status != 200 or not bid:
            return 1
        deleted = delete_profile_named(name)
        if deleted != 0:
            return deleted
        status, raw = request("POST", "/v1/profiles", mac_profile_body(name, bid, cert_id))
        if status == 409:
            deleted = delete_profile_named(name)
            if deleted != 0:
                return deleted
            status, raw = request("POST", "/v1/profiles", mac_profile_body(name, bid, cert_id))
        if status == 403:
            sys.stderr.write("profile create forbidden: HTTP 403\n")
            return 3
        if status not in (200, 201):
            sys.stderr.write("profile create failed for %s: HTTP %s\n" % (identifier, status))
            return 1
        content = json.loads(raw.decode())["data"]["attributes"]["profileContent"]
        open(os.path.join(out_dir, filename), "wb").write(base64.b64decode(content))
        sys.stderr.write("created Mac App Store profile for %s using %s\n" % (identifier, cert_id))
    return 0


def main(argv):
    cmd = argv[1] if len(argv) > 1 else ""
    if cmd == "team-id":
        return team_id()
    if cmd == "refresh-ios-profiles":
        return refresh_ios_profiles(argv[2])
    if cmd == "mac-prereq":
        return mac_prereq()
    if cmd == "mac-installer-certs":
        return mac_installer_certs()
    if cmd == "refresh-mac-profiles":
        return refresh_mac_profiles(argv[2])
    sys.stderr.write(
        "usage: asc_api.py team-id | refresh-ios-profiles DIR | mac-prereq | mac-installer-certs | refresh-mac-profiles DIR\n"
    )
    return 1


if __name__ == "__main__":
    sys.exit(main(sys.argv))
