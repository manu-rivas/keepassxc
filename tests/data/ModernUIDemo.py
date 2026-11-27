# Generates the SYNTHETIC KeePass XML used to build tests/data/ModernUIDemo.kdbx (password "a"). All data is fake.
# Usage: python3 ModernUIDemo.py demo.xml && keepassxc-cli import -p demo.xml ModernUIDemo.kdbx
import base64, os, sys
from xml.sax.saxutils import escape
def uid(): return base64.b64encode(os.urandom(16)).decode()
def s(k, v, prot=False):
    p = ' ProtectInMemory="True"' if prot else ''
    return f'<String><Key>{escape(k)}</Key><Value{p}>{escape(v)}</Value></String>'
def entry(title, user, pw, url='', notes='', tags='', extra=(), expired=False, icon=0, mod='2026-11-20T10:00:00Z'):
    t = f'<Times><CreationTime>2025-06-01T09:00:00Z</CreationTime><LastModificationTime>{mod}</LastModificationTime><Expires>{"True" if expired else "False"}</Expires><ExpiryTime>2025-10-01T00:00:00Z</ExpiryTime></Times>'
    x = ''.join(s(k, v, p) for k, v, p in extra)
    return (f'<Entry><UUID>{uid()}</UUID><IconID>{icon}</IconID><Tags>{escape(tags)}</Tags>{t}'
            + s('Title', title) + s('UserName', user) + s('Password', pw, True) + s('URL', url) + s('Notes', notes) + x + '</Entry>')
RB=uid()
def group(name, body, icon=48, gid=None):
    return f'<Group><UUID>{gid or uid()}</UUID><Name>{escape(name)}</Name><IconID>{icon}</IconID>{body}</Group>'
otp = ('otp', 'otpauth://totp/Demo:alex?secret=JBSWY3DPEHPK3PXP&issuer=Demo&period=30&digits=6', True)
social = ''.join([
    entry('Mastodon', 'alex@example.com', 'Qm7#vR2!pLx9@wZ4', 'https://social.example.org', tags='Social', icon=1, mod='2026-11-25T08:00:00Z'),
    entry('Photo Share', 'alex.demo', 'correct-horse-battery', 'https://photos.example.com', tags='Social;Personal', icon=1),
    entry('Forum', 'alex_d', 'password1', 'https://forum.example.net', notes='Old account, rotate soon.', tags='Social', icon=1),
])
work = ''.join([
    entry('Git Hosting', 'alex@work.example', 'Tz8$kq1-Vb5^nM0&', 'https://git.example.com', tags='Work', extra=[otp, ('Recovery code', 'DEMO-1234-5678-ABCD', True), ('Team', 'Platform', False)], icon=12, mod='2026-11-26T15:30:00Z'),
    entry('Cloud Console', 'alex.ops', 'Lw3!Xe7@Ry2#Ua9$', 'https://console.cloud.example', tags='Work', extra=[otp], icon=12),
    entry('VPN', 'adoe', 'Expired-Pass-01', 'vpn.example.internal', notes='Synthetic VPN profile for demo.', tags='Work', expired=True, icon=27),
])
finance = ''.join([
    entry('Demo Bank', 'customer-0042', 'Bk9^Hj2&Mn5*Pq8!', 'https://bank.example', notes='Synthetic banking entry.\nPIN is stored as a protected field.', tags='Finance', extra=[('PIN', '9341-DEMO-PIN', True)], icon=66),
    entry('Card Wallet', 'alex', 'Wa11et-Demo-77', 'https://wallet.example', tags='Finance', icon=66),
])
root = (entry('Email', 'alex@example.com', 'Em4!lDemo#2026', 'https://mail.example.com', tags='Personal', extra=[otp], icon=19, mod='2026-11-27T07:45:00Z')
        + entry('Wi-Fi Home', '', 'demo-wifi-passphrase', '', notes='Router: Demo-AP-5G', icon=3)
        + group('Social', social) + group('Work', work) + group('Finance', finance, 37)
        + group('Recycle Bin', '', 43, RB))
xml = ('<?xml version="1.0" encoding="utf-8" standalone="yes"?><KeePassFile><Meta><Generator>demo</Generator>'
       '<DatabaseName>Demo Vault</DatabaseName><RecycleBinEnabled>True</RecycleBinEnabled><RecycleBinUUID>' + RB + '</RecycleBinUUID></Meta><Root>'
       + group('Demo Vault', root) + '</Root></KeePassFile>')
open(sys.argv[1], 'w').write(xml)
