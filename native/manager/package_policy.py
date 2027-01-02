"""Exact identities and minimum grants for our two independent Manager apps."""
from typing import NamedTuple


class Profile(NamedTuple):
    app: str
    name: str
    compat: str
    grants: dict


PROFILES = {
    "demo": Profile("suprapro", "SupraPro Demo", "suprapro-evo-1", {
        "bridge": "1.7", "bridge-uses": "show,runner,controller", "bridge-optional": "",
    }),
    "live": Profile("suprapro-live", "SupraPro", "suprapro-live-evo-1", {
        "bridge": "1.8", "bridge-uses": "show,controller,most", "bridge-optional": "",
        "bridge-most": "rx:06.F0.050,tx:06.F0.050,ctl:06.F0",
    }),
}


def validate(fields, kind, sequence):
    profile = PROFILES[kind]
    version = "build" if kind == "live" and int(sequence) >= 8 else kind
    if (fields["app"] != profile.app or fields["sequence"] != str(sequence)
            or fields["version"] != f"{version}-{sequence}"):
        raise ValueError("Unexpected application, sequence or version")
    grants = {k: v for k, v in fields.items() if k.startswith("bridge")}
    expected = profile.grants
    if kind == "live" and str(sequence) == "1":
        expected = {"bridge": "1.8", "bridge-uses": "show,controller,diag", "bridge-optional": "",
                    "bridge-diag": "12:read"}
    if kind == "live" and int(sequence) >= 9:
        expected = {**expected, "bridge-uses": "show,controller,most,car-data",
                    "bridge-cds": "driving.acceleratorPedal"}
    if kind == "live" and int(sequence) >= 10:
        expected["bridge-cds"] = "driving.acceleratorPedal,engine.RPMSpeed,driving.speedActual,driving.acceleration,driving.brakeContact"
    if kind == "live" and int(sequence) >= 13:
        direct = int(sequence) >= 15
        if direct:
            expected["bridge-most"] += ",ctl:05.00"
        expected["bridge-most"] += ",rx:05.00.C1F,rx:05.00.C01,rx:05.00.C02,rx:05.00.C09"
        expected["bridge-most"] += (",tx:05.00.C1F,tx:05.00.C01,tx:05.00.C02,tx:05.00.C09" if direct else
                                    ",sub:05.00.C1F,sub:05.00.C01,sub:05.00.C02,sub:05.00.C09")
    if kind == "live" and int(sequence) >= 14:
        expected["bridge-cds"] += ",driving.clutchPedal,driving.gear"
    if kind == "live" and int(sequence) >= 19:
        expected["bridge-uses"] += ",diag"
        expected["bridge-diag"] = "12:read"
    if kind == "live" and int(sequence) >= 20:
        expected["bridge-cds"] += ",vehicle.units"
    if grants != expected:
        raise ValueError(f"Unexpected {kind} permissions")
    return profile


LIVE_SETTINGS = [
    "temperature|Temperature|celsius|celsius,fahrenheit",
    "speed|Speed|kmh|kmh,mph",
    "boost|Boost pressure|psi|psi,bar,kpa",
    "oil|Oil pressure|psi|psi,bar,kpa",
    "boost_max|Boost scale max (PSI)|30|20,25,30,40",
    "first|Opening page|overview|overview,sprint,signals,session",
]


TYRE_SETTINGS = ['tyres|Tyre pressure|psi|psi,bar,kpa', 'overview|Overview panel|speed|speed,tyres']


DETAIL_SETTINGS = [
    "requests|Engine requests|auto|auto,single",
    "diagnostics|Diagnostics|standard|standard,extended",
]


def manifest_fields(manifest, kind, sequence):
    fields = {}
    settings = []
    for line in manifest.decode("ascii").splitlines():
        key, value = line.split("=", 1)
        if key == "setting":
            settings.append(value)
            continue
        if key in fields and key not in ("property", "text"):
            raise ValueError(f"Repeated {key}")
        fields[key] = value
    wanted = LIVE_SETTINGS if kind == "live" and int(sequence) >= 5 else []
    if kind == "live" and int(sequence) >= 13:
        wanted = wanted + TYRE_SETTINGS
    if kind == "live" and int(sequence) >= 16:
        wanted = [s + ",cooling,fuel" if s.startswith("first|") else s for s in wanted] + DETAIL_SETTINGS
    if kind == "live" and int(sequence) >= 17:
        wanted = wanted + ["reports|Health reports|local|local,off"]
    if kind == "live" and int(sequence) >= 19:
        default = "manager" if int(sequence) >= 20 else "most"
        wanted = wanted + [f"transport|Engine connection|{default}|most,fallback,manager"]
    if kind == "live" and int(sequence) >= 24:
        wanted = ["boost_max|Boost scale max (PSI)|15|15,20,25,30,40" if s.startswith("boost_max|") else s
                  for s in wanted]
    if kind == "live" and int(sequence) >= 25:
        wanted = [s + ",trial" if s.startswith("requests|") else s for s in wanted]
    if kind == "live" and int(sequence) >= 26:
        wanted = ["first|Opening page|daily|daily,sport,track,overview,sprint,signals" if s.startswith("first|") else s for s in wanted]
    if settings != wanted:
        raise ValueError("Unexpected app settings")
    profile = validate(fields, kind, sequence)
    if fields["compat"] != profile.compat or fields["platform"] != "qnx6.5-armv7le":
        raise ValueError("Unexpected compatibility family or platform")
    return fields


def check_inventory(data, kind, sequence, *, first_install=False):
    """Check Manager 0.43's /v1/apps snapshot before offering a package."""
    header, *rows = data.decode("ascii").splitlines()
    if header != f"APPS\t{len(rows)}":
        raise ValueError("Incomplete app inventory")
    apps = {}
    for row in rows:
        app, _, installed, running = row.split("\t")
        if app in apps or not installed.isdecimal() or running not in ("0", "1"):
            raise ValueError("Invalid app inventory")
        apps[app] = int(installed), running == "1"
    target = PROFILES[kind].app
    if first_install:
        if kind != "live" or target in apps:
            raise ValueError("Expected a first SupraPro install")
    elif target not in apps or apps[target][0] >= sequence:
        raise ValueError("Expected an installed app and a newer build")
    for profile in PROFILES.values():
        if apps.get(profile.app, (0, False))[1]:
            raise ValueError(f"Stop {profile.name} before transferring")
