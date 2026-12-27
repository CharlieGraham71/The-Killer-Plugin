"""The 62 factory presets. Writes src/presets.inc; levels.json holds the Master level that puts each one at -6 dBFS peak.
Usage (from mpc-sdk): make_presets.py write | level      (level: renders every preset with the built plugin and updates levels.json)"""
import sys,json,os,re,subprocess,wave,array
from concurrent.futures import ThreadPoolExecutor
P='plugins/Model X-D/'; H=P+'presets-src/'; LV=H+'levels.json'
# waves 0 saw 1 square 2 tri 3 sine 4 shark 5 pulse 6 supersaw 7 sync | octave 0 32' .. 4 2' | mode 0 poly 1 legato 2 retrig 3 unison
# filter 0 ladder 1 OTA 2 SEM 3 diode 4 MS-20 | mod source 1 env3 2 lfo1 3 lfo2 4 velocity 5 pressure 6 wheel 7 slide
# mod dest 0 pitch 1 pwm 2 cutoff 3 reso 4 drive 5 pan 6 amp 7 vibrato 8 x-mod 9 detune 10 osc2 pitch | lfo 0 sine 1 tri 2 saw 3 square 4 S&H 5 random
S=[
# ---- basses
('Bass - Subquake 808','bass','MODE=2 W1=3 O1=1 M1=100 M2=0 M3=0 SUB=0 DRIFT=0 KEY=0 CUT=1500 RES=0 FENV=0 DRV=42 AA=1 AD=2200 AS=0 AR=600 MA=1 MD=70 MS=0 S3=1 D3=0 X3=62 SATA=22 VFIL=0 VAMP=35'),
('Bass - Reese Detune','bass','MODE=3 UNI=7 DET=62 SPREAD=85 O1=1 O2=1 O3=1 W3=0 F2=14 F3=-13 SUB=70 SUBW=2 CUT=620 RES=14 FENV=8 DRV=38 AS=100 AR=160 GLIDE=60 S3=2 D3=2 X3=16 LS1=B2 LW1=1 SATA=32 SATP=1 CMODE=4 CMIX=22'),
('Bass - Acid 303 Squelch','acid','MODE=1 FTYPE=3 O1=1 M1=95 M2=0 M3=0 SUB=0 CUT=300 RES=80 FENV=50 ACCENT=85 DRV=48 AD=600 AS=45 AR=60 FA=1 FD=240 FS=3 FR=90 VFIL=60 GLIDE=55 SATA=28 SATP=1 DRIFT=10'),
('Bass - Analog Moog Punch','bass','MODE=1 O1=1 O2=1 O3=0 M3=45 CUT=420 RES=18 FENV=42 DRV=45 SUB=45 AS=85 AR=90 FD=380 FS=12 GLIDE=30 KEY=40 BASS=80'),
('Bass - FM Metallic Growl','bass','MODE=2 W1=3 W2=3 W3=3 O1=1 O2=1 O3=3 F3=3 M1=55 M2=95 M3=0 SUB=45 SUBW=2 XMOD=58 OFM=34 S3=2 D3=8 X3=26 LS1=E8 LW1=1 CUT=1500 RES=22 FENV=28 DRV=52 AS=85 AR=110 SATA=30 SATP=1'),
('Bass - Wavefold Monster','bass','MODE=2 W1=2 W2=0 O1=1 O2=1 M1=95 M2=35 M3=0 SUB=55 SUBW=2 CUT=1100 RES=30 FENV=45 FD=520 FS=25 DRV=40 SATA=72 SATT=2 SATP=1 AS=90 AR=120 S3=2 D3=2 X3=14 LR1=3.2'),
('Bass - Dub Reggae Sine','bass','MODE=1 W1=3 W2=2 O1=1 O2=1 M1=100 M2=22 M3=0 SUB=0 CUT=480 RES=5 FENV=6 DRV=18 AA=6 AS=95 AR=140 GLIDE=45 DRIFT=15 VFIL=10'),
('Bass - Rubber Funk','bass','MODE=2 FTYPE=2 W1=5 W2=0 O1=1 O2=1 M1=80 M2=45 M3=0 SHAPE=38 SUB=40 CUT=380 RES=52 FENV=46 FA=4 FD=210 FS=6 DRV=30 AD=420 AS=40 AR=80 VFIL=65'),
('Bass - Garage Organ Bass','bass','MODE=2 W1=3 W2=3 W3=3 O1=1 O2=2 O3=3 M1=95 M2=62 M3=30 SUB=0 XMOD=20 CUT=5200 FENV=0 DRV=30 AA=1 AD=380 AS=35 AR=70 DRIFT=8 F2=0 F3=0 SATA=18'),
('Bass - Dark Drone','drone','W1=0 W2=0 W3=1 O1=1 O2=1 O3=0 F2=11 F3=-9 M3=55 SUB=50 CUT=260 RES=34 FENV=6 DRV=40 DRIFT=60 AA=900 AD=4000 AS=90 AR=2200 S3=3 D3=2 X3=20 LR2=.12 S4=2 D4=5 X4=40 LR1=.2 RMIX=26 RDEC=6 ROUTE=1 HPC=35'),
('Bass - Percussive Wood','bass','MODE=2 W1=3 W2=3 O1=1 O2=3 F2=702 M1=95 M2=30 M3=0 XMOD=34 SUB=15 CUT=1900 RES=12 FENV=35 FD=90 FS=0 AA=1 AD=260 AS=0 AR=120 MA=1 MD=22 MS=0 S3=1 D3=0 X3=45 DRV=22 KEY=50'),
('Bass - Unison Saw','bass','MODE=3 UNI=5 DET=42 SPREAD=75 W3=0 O1=1 O2=1 O3=2 M3=28 SUB=55 CUT=1500 RES=12 FENV=30 FD=450 FS=30 DRV=35 AS=90 AR=110 CMODE=4 CMIX=15'),
# ---- leads
('Lead - Screaming Sync','lead','MODE=1 SYNC2=1 M1=0 M2=95 M3=0 W2=0 F2=300 SUB=10 S3=1 D3=10 X3=62 MA=4 MD=900 MS=25 CUT=6500 RES=16 FENV=10 DRV=52 AS=95 AR=180 GLIDE=40 DMIX=22 DSYNC=ED RMIX=14'),
('Lead - Liquid Portamento','lead','MODE=1 W1=0 W2=5 SHAPE=40 F2=6 M3=0 SUB=12 CUT=1900 RES=34 FENV=22 DRV=28 AA=12 AS=90 AR=260 GLIDE=190 DMIX=26 RMIX=18 S3=3 D3=1 X3=28'),
('Lead - G-Funk Whistle','lead','MODE=1 W1=3 W2=2 O1=3 O2=3 F2=0 M1=90 M2=22 M3=0 SUB=0 CUT=5200 RES=5 FENV=0 DRV=12 AA=14 AS=100 AR=120 GLIDE=130 S3=2 D3=7 X3=16 LR1=5.6 LF1=500 S4=2 D4=7 X4=0 DMIX=15 RMIX=12'),
('Lead - Supersaw Anthem','lead','W1=6 W2=6 W3=0 O2=3 O3=1 M2=48 M3=30 DET=52 SUB=20 CUT=7200 RES=8 FENV=15 DRV=14 AA=4 AS=92 AR=380 CMODE=4 CMIX=28 DMIX=20 DSYNC=ED RMIX=28 RDEC=3 ROUTE=1 HPC=130'),
('Lead - Vintage Brass','lead','MODE=2 F2=8 W3=0 O3=1 M3=35 SUB=10 CUT=620 RES=12 FENV=42 FA=55 FD=600 FS=55 DRV=36 AA=18 AS=92 AR=170 VFIL=55 SATA=25 SATP=1 RMIX=16 RTYPE=1 S3=2 D3=7 X3=14 LF1=700 GLIDE=25'),
('Lead - Nasal Bandpass','lead','MODE=1 FTYPE=2 SLOPE=66.7 W1=5 W2=0 SHAPE=24 M3=0 SUB=0 CUT=1500 RES=58 FENV=16 KEY=70 DRV=42 AS=95 AR=150 GLIDE=45 DMIX=24 S3=2 D3=2 X3=8 LR1=4.8'),
('Lead - Cyber FM Bell','lead','W1=3 W2=3 W3=3 O1=3 O2=2 O3=4 F2=0 F3=0 M1=12 M2=95 M3=8 SUB=0 XMOD=46 S3=1 D3=8 X3=30 MA=1 MD=700 MS=0 CUT=9000 FENV=0 DRV=6 AA=1 AD=1700 AS=22 AR=900 DRIFT=8 DMIX=26 RMIX=30 RTYPE=1'),
('Lead - Lo-Fi Tape Drift','lead','W1=2 W2=0 M2=35 M3=0 F2=9 SUB=10 DRIFT=95 CUT=1700 RES=10 FENV=12 DRV=48 AA=15 AS=85 AR=350 SATA=48 SATP=1 DMIX=30 DWOW=85 DHI=2800 NLEV=4 NTYPE=1 S3=3 D3=0 X3=9 LW2=5 LR2=1.6 RMIX=14'),
('Lead - Poly Pressure','lead','W3=0 F2=8 M3=25 SUB=15 CUT=950 RES=26 FENV=18 DRV=30 AA=8 AS=90 AR=300 X2=62 X5=55 S3=5 D3=9 X3=45 S4=5 D4=4 X4=30 RMIX=20 DMIX=16'),
('Lead - Shimmer Fifths','lead','W1=6 W2=6 F2=702 W3=3 O3=3 F3=0 M1=70 M2=52 M3=30 SUB=0 DET=40 CUT=4800 RES=10 FENV=12 AA=25 AS=90 AR=900 CMODE=3 CMIX=55 DMIX=26 RMIX=42 RDEC=5.5 ROUTE=1 HPC=180'),
# ---- pads
('Pad - Blade Runner Brass','pad','W3=0 O3=2 F2=11 F3=-9 SUB=12 DRIFT=55 CUT=520 RES=16 FENV=44 AA=260 AD=2500 AS=85 AR=2600 FA=700 FD=2600 FS=48 FR=2400 DRV=22 S3=2 D3=0 X3=7 LR1=4.6 LF1=1500 CMODE=4 CMIX=45 DMIX=14 DSYNC=QD RMIX=46 RDEC=7.5 RSIZE=90 RPRE=40'),
('Pad - Lush Ensemble','pad','W3=0 O3=3 M3=25 F2=9 F3=-7 SUB=15 CUT=2100 RES=6 FENV=10 DRV=10 AA=380 AS=95 AR=1500 CMODE=4 CMIX=85 CWID=100 RMIX=32 RDEC=3.8 S3=3 D3=1 X3=30 DRIFT=40'),
('Pad - Warm Tape Strings','pad','FTYPE=1 W1=0 W2=0 W3=0 O3=3 M3=30 F2=10 F3=-8 SUB=8 CUT=1500 RES=8 FENV=14 FA=600 AA=320 AS=92 AR=1100 SATA=42 SATP=1 DRV=20 CMODE=2 CMIX=60 DRIFT=60 DMIX=10 DWOW=70 RMIX=26 ROUTE=1 HPC=110'),
('Pad - Dark Glass Sweep','pad','W1=3 W2=3 W3=2 O1=2 O2=3 O3=2 F2=0 M1=60 M2=70 M3=40 XMOD=30 S3=3 D3=8 X3=26 LR2=.11 SUB=0 CUT=1300 RES=40 FENV=20 FA=2600 FD=4000 FS=40 AA=700 AS=90 AR=2600 S4=3 D4=2 X4=26 CMODE=4 CMIX=40 RMIX=46 RDEC=8 RDAMP=60'),
('Pad - Hollow PWM Choir','pad','FTYPE=2 SLOPE=14 W1=5 W2=5 O2=3 M2=45 M3=0 F2=7 SHAPE=50 S3=3 D3=1 X3=62 LR2=.33 SUB=18 CUT=1400 RES=28 FENV=12 AA=420 AS=92 AR=1600 CMODE=4 CMIX=60 RMIX=36 RDEC=4.5'),
('Pad - Cosmic S&H Drift','pad','FTYPE=2 SLOPE=30 W3=0 F2=12 F3=-11 M3=35 SUB=0 CUT=1300 RES=55 FENV=8 AA=500 AS=90 AR=2400 LW1=4 LS1=E8 S3=2 D3=2 X3=26 S4=3 D4=5 X4=55 LR2=.2 DMIX=32 DSYNC=ED DFB=52 RMIX=40 RDEC=7 DRIFT=60'),
('Pad - Velvet Sub Pad','pad','W1=2 W2=2 W3=3 O1=2 O2=2 O3=1 F2=8 M3=60 SUB=42 SUBW=2 CUT=760 RES=5 FENV=6 DRV=14 AA=550 AS=95 AR=1900 CMODE=1 CMIX=60 RMIX=30 RDEC=4.5 RDAMP=60'),
('Pad - Analog Horizon','pad','FTYPE=1 W1=0 W2=5 W3=0 O3=1 SHAPE=42 F2=6 F3=-6 M3=35 SUB=12 CUT=820 RES=20 FENV=30 FA=1900 FD=3500 FS=55 FR=2000 AA=650 AS=90 AR=2300 CMODE=3 CMIX=50 RMIX=38 RDEC=6 S3=3 D3=2 X3=10 LR2=.15'),
('Pad - Evolving Filter','pad','FTYPE=2 SLOPE=0 W1=6 W2=7 SHAPE=35 M2=35 M3=0 DET=45 SUB=10 CUT=700 RES=46 FENV=16 FA=3000 AA=600 AS=92 AR=2400 LS1=B2 LW1=1 S3=2 D3=2 X3=42 S4=3 D4=1 X4=50 LR2=.17 CMODE=4 CMIX=35 DMIX=18 RMIX=36 RDEC=6'),
('Pad - Dusty Cassette','pad','W1=2 W2=0 M2=45 M3=0 F2=12 SUB=10 NTYPE=2 NLEV=16 DRIFT=95 CUT=1100 RES=8 FENV=10 DRV=36 AA=260 AS=88 AR=1300 SATA=55 SATP=1 CMODE=1 CMIX=55 CNOISE=1 DMIX=16 DWOW=90 DHI=2400 RMIX=22 ROUTE=1 HPC=160'),
# ---- plucks and keys
('Pluck - Snappy Marimba','keys','W1=3 W2=3 O1=2 O2=4 F2=0 M1=100 M2=22 M3=0 SUB=0 XMOD=16 CUT=4200 FENV=20 FD=70 FS=0 RES=0 DRV=8 AA=1 AD=430 AS=0 AR=380 DRIFT=6 RMIX=14 RTYPE=1 RDEC=1.3 KEY=60'),
('Pluck - House Chord Stab','stab','CHORD=7 W1=0 W2=1 W3=0 O3=3 M2=50 M3=30 F2=6 SUB=15 CUT=900 RES=26 FENV=42 FA=1 FD=230 FS=8 FR=200 DRV=26 AA=1 AD=420 AS=0 AR=260 CMODE=1 CMIX=50 DMIX=26 DSYNC=ED RMIX=20 RTYPE=1 ROUTE=1 HPC=160'),
('Pluck - Glass Kalimba','keys','W1=3 W2=3 O1=4 O2=3 F1=0 F2=0 M1=14 M2=95 M3=0 SUB=0 XMOD=30 S3=1 D3=8 X3=36 MA=1 MD=60 MS=0 CUT=8000 FENV=0 DRV=5 AA=1 AD=900 AS=0 AR=800 DRIFT=8 DMIX=22 RMIX=28 RTYPE=1 RDEC=2.2'),
('Pluck - Retro Synthwave','keys','W1=0 W2=5 W3=0 O3=1 SHAPE=36 F2=8 M3=40 SUB=20 CUT=780 RES=28 FENV=50 FA=1 FD=300 FS=10 FR=280 DRV=24 AA=1 AD=700 AS=20 AR=350 CMODE=2 CMIX=55 DMIX=30 DSYNC=ED DFB=45 RMIX=22'),
('Pluck - Mutated Harp','keys','W1=4 W2=3 O2=3 M2=45 M3=0 F2=3 SUB=0 XMOD=22 MUT=35 VARI=23 CUT=1700 RES=18 FENV=40 FA=1 FD=420 FS=0 AA=1 AD=1300 AS=0 AR=1100 SPREAD=100 DMIX=24 RMIX=34 RDEC=3.5'),
('Keys - Warm Analog Poly','keys','FTYPE=1 F2=7 W2=5 SHAPE=44 M3=20 SUB=15 CUT=1200 RES=12 FENV=30 FD=900 FS=30 DRV=22 AA=2 AD=1500 AS=60 AR=340 CMODE=1 CMIX=55 RMIX=14 VFIL=50'),
('Keys - Detuned Lo-Fi EP','keys','W1=3 W2=3 O1=2 O2=2 F2=9 W3=3 O3=4 F3=0 M1=80 M2=75 M3=7 SUB=0 XMOD=20 DRIFT=70 CUT=2600 FENV=12 FD=500 FS=20 DRV=34 AA=2 AD=2200 AS=25 AR=420 SATA=40 SATP=1 S3=3 D3=5 X3=45 LR2=4.2 CMODE=4 CMIX=35 DWOW=80 DMIX=10 RMIX=14 NTYPE=2 NLEV=8'),
('Keys - Clavinet Bite','keys','FTYPE=2 SLOPE=50 W1=5 W2=5 SHAPE=18 O2=3 F2=0 M2=40 M3=0 SUB=0 CUT=1500 RES=42 FENV=34 FA=1 FD=170 FS=20 DRV=46 AA=1 AD=750 AS=15 AR=70 VFIL=60 DRIFT=12 KEY=60 SATA=20'),
('Keys - Toy Box FM','keys','W1=3 W2=3 W3=3 O1=4 O2=3 O3=3 F2=0 F3=8 M1=18 M2=85 M3=25 SUB=0 XMOD=38 OFM=14 CUT=7000 FENV=0 DRV=10 AA=1 AD=600 AS=10 AR=420 DRIFT=30 CMODE=3 CMIX=35 RMIX=22 RTYPE=1'),
('Keys - Harpsichord','keys','W1=5 W2=0 W3=0 O1=2 O2=3 O3=4 SHAPE=14 F2=3 F3=0 M1=75 M2=55 M3=22 SUB=0 CUT=9000 RES=6 FENV=0 DRV=8 AA=1 AD=1500 AS=0 AR=160 VAMP=20 VFIL=10 DRIFT=10 ROUTE=1 HPC=240 RMIX=20 RDEC=1.9'),
# ---- arps and effects
('Arp - Berlin School 16th','arp','ARP=1 ARATE=5 AOCT=2 AGATE=45 W3=0 F2=6 M3=30 SUB=18 CUT=620 RES=40 FENV=36 FA=1 FD=190 FS=6 DRV=24 AA=1 AD=320 AS=25 AR=110 LS1=B4 LW1=1 S3=2 D3=2 X3=34 DMIX=34 DSYNC=ED DFB=50 RMIX=18'),
('Arp - Trance Gate Pulse','arp','ARP=5 ARATE=5 AOCT=1 AGATE=48 W1=6 W2=6 O2=3 M2=45 M3=0 DET=48 SUB=15 CUT=5200 RES=10 FENV=10 AA=2 AD=500 AS=90 AR=60 CMODE=4 CMIX=30 DMIX=26 DSYNC=ED RMIX=28 ROUTE=1 HPC=170'),
('Arp - Random Sci-Fi','arp','ARP=4 ARATE=5 AOCT=4 AGATE=35 W1=3 W2=3 O1=3 O2=2 F2=0 M1=20 M2=90 M3=0 SUB=0 XMOD=40 S3=3 D3=8 X3=35 LW2=4 LS2=S16 CUT=5000 RES=20 FENV=10 AA=1 AD=240 AS=10 AR=160 DMIX=36 DSYNC=QT DFB=55 RMIX=32 SPREAD=100'),
('Arp - Dark Techno Bass','arpb','ARP=3 ARATE=5 AOCT=2 AGATE=40 MODE=2 FTYPE=4 SLOPE=16 O1=1 O2=1 W2=1 M2=45 M3=0 SUB=50 CUT=420 RES=46 FENV=34 FA=1 FD=150 FS=5 DRV=55 AA=1 AD=260 AS=30 AR=60 SATA=36 SATP=1 S3=2 D3=2 X3=18 LS1=B2 DMIX=12'),
('FX - Riser Sweep','fx','W1=6 W2=0 F2=12 M3=0 NTYPE=0 NLEV=45 SUB=0 DET=70 KEY=0 CUT=260 RES=42 FENV=0 AA=1500 AS=100 AR=700 MA=8000 MD=12000 MS=100 MR=500 S3=1 D3=2 X3=95 S4=1 D4=0 X4=70 CMODE=4 CMIX=40 RMIX=40 RDEC=6 DMIX=18'),
('FX - Tape Power Down','fx','F2=8 W3=0 CUT=2600 RES=8 FENV=0 DRV=30 AA=5 AS=100 AR=60 MA=2600 MD=12000 MS=100 MR=60 S3=1 D3=0 X3=-100 S4=1 D4=2 X4=-60 SATA=45 SATP=1 DRIFT=60 RMIX=14'),
('FX - Sub Drop Impact','fx','MODE=2 W1=3 O1=1 M1=100 M2=0 M3=0 SUB=0 KEY=0 NTYPE=1 NLEV=28 CUT=300 RES=5 FENV=60 FA=1 FD=160 FS=0 DRV=50 AA=1 AD=4500 AS=0 AR=2500 MA=1 MD=1500 MS=0 S3=1 D3=0 X3=92 SATA=30 RMIX=32 RDEC=5 RLO=90'),
('FX - Radio Static Glitch','fx','FTYPE=2 SLOPE=66.7 M1=16 M2=0 M3=0 W1=7 NTYPE=2 NLEV=100 SUB=0 CUT=1700 RES=62 FENV=0 DRV=60 LW1=4 LS1=S16 LW2=4 LS2=T32 S3=2 D3=2 X3=52 S4=3 D4=6 X4=95 AA=1 AS=100 AR=80 SATA=65 SATT=1 SATP=1 DMIX=20 DSYNC=S16 DFB=55'),
# ---- vintage
('Juno - Pad I+II','pad','OSCM=1 FTYPE=1 W1=0 W2=5 SHAPE=38 S3=3 D3=1 X3=40 LR2=.5 M1=70 M2=65 M3=0 F2=0 SUB=28 CUT=1150 RES=12 FENV=16 FA=700 AA=420 AS=90 AR=1500 JHPF=0 CMODE=3 CMIX=65 DRV=8'),
('Juno - Funk Bass','bass','OSCM=1 FTYPE=1 MODE=2 W1=0 W2=5 O1=1 O2=1 F2=0 M1=70 M2=50 M3=0 SUB=75 CUT=340 RES=36 FENV=46 FA=1 FD=230 FS=8 AA=1 AD=480 AS=45 AR=70 CMODE=1 CMIX=30 DRV=12 VFIL=50'),
('Juno - Brass','keys','OSCM=1 FTYPE=1 W1=0 W2=5 SHAPE=46 F2=0 M1=85 M2=35 M3=0 SUB=12 CUT=560 RES=8 FENV=44 FA=45 FD=520 FS=55 FR=220 AA=14 AS=92 AR=230 JHPF=1 CMODE=2 CMIX=55 DRV=10 VFIL=40'),
('OB - Jump Brass','keys','FTYPE=2 SLOPE=0 F2=13 W3=0 F3=-12 O3=2 M3=45 SUB=0 CUT=2600 RES=8 FENV=24 FA=6 FD=500 FS=60 AA=4 AS=95 AR=200 DRIFT=50 DRV=24 SPREAD=90 RMIX=24 RTYPE=1 DET=40'),
('OB - Wide Strings','pad','FTYPE=2 SLOPE=8 F2=12 W3=0 O3=3 F3=-10 M3=38 SUB=0 CUT=2300 RES=12 FENV=8 AA=360 AS=92 AR=1300 DRIFT=65 SPREAD=100 CMODE=4 CMIX=40 RMIX=30 ROUTE=1 HPC=150'),
('OB - Sunset Pad','pad','FTYPE=2 SLOPE=10 W1=0 W2=5 SHAPE=40 F2=9 M3=0 SUB=10 CUT=900 RES=24 FENV=26 FA=1400 FD=3000 FS=45 AA=520 AS=88 AR=2100 DRIFT=60 SPREAD=100 S3=3 D3=2 X3=12 LR2=.2 DMIX=16 RMIX=36 RDEC=5'),
('303 - Acid Squelch','acid','OSCM=1 MODE=1 FTYPE=3 W1=1 O1=1 M1=95 M2=0 M3=0 SUB=0 CUT=240 RES=90 FENV=56 ACCENT=100 DRV=62 AD=500 AS=35 AR=50 FA=1 FD=170 FS=0 FR=70 VFIL=70 GLIDE=60 SATA=42 SATP=1 DMIX=18 DSYNC=ED'),
('Prophet - Poly-Mod','lead','SYNC2=1 W1=2 W2=0 M1=30 M2=90 M3=0 F2=400 XMOD=24 S3=1 D3=10 X3=48 S4=1 D4=8 X4=26 MA=2 MD=1100 MS=10 SUB=0 CUT=3800 RES=22 FENV=18 DRV=26 AA=2 AD=1500 AS=65 AR=320 DRIFT=35 RMIX=16'),
('MS-20 - Screamer','lead','MODE=1 FTYPE=4 SLOPE=44 W1=0 W2=1 O2=1 M2=60 M3=0 SUB=0 CUT=900 RES=82 FENV=34 FA=8 FD=600 FS=40 DRV=72 AS=95 AR=120 GLIDE=50 S3=2 D3=2 X3=10 LR1=5.5 SATA=30 SATP=1 DMIX=16'),
('Hybrid - Juno-Moog Stack','bass','OSCM=1 FTYPE=0 MODE=2 W1=0 W2=5 O1=1 O2=1 W3=0 O3=0 F2=0 F3=0 M1=75 M2=55 M3=45 SUB=60 CUT=460 RES=22 FENV=42 FD=360 FS=18 DRV=40 AS=80 AR=110 CMODE=1 CMIX=35 BASS=80'),
('Hybrid - OB-303 Lead','lead','MODE=1 FTYPE=3 F2=12 W3=0 F3=-10 M3=35 SUB=10 CUT=620 RES=66 FENV=44 ACCENT=70 FD=420 FS=20 DRV=44 AS=85 AR=140 GLIDE=70 DRIFT=45 DMIX=24 DSYNC=ED RMIX=14'),
('Hybrid - Drift Keys','keys','FTYPE=1 F2=10 W2=2 M2=55 M3=0 SUB=16 DRIFT=85 CUT=1300 RES=14 FENV=28 FD=1100 FS=28 AA=2 AD=1900 AS=45 AR=480 DRV=30 SATA=28 SATP=1 CMODE=2 CMIX=45 DMIX=14 DWOW=60 RMIX=20'),
]
def vals(x): return [k.split('=') for k in x.split()]
def write():
    lv=json.load(open(LV)) if os.path.exists(LV) else {}; o=[]
    for n,_,x in S:
        assert len(n)<=24,n; ks=[k for k,_ in vals(x)]; assert len(set(ks))==len(ks) and 'VOL' not in ks,(n,ks)
        f=lambda v: v if not re.search(r'\.',v) else v+'f'
        o.append('prog("%s", {{VOL, %.1ff}, %s});'%(n,lv.get(n,-10),', '.join('{%s, %s}'%(k,f(v)) for k,v in vals(x))))
    assert len({n for n,_,_ in S})==len(S)==62; open(P+'src/presets.inc','w').write('// Made by presets-src/make_presets.py: edit that file, not this one.\n'+'\n'.join(o)+'\n')
N=lambda *a:[':'.join(map(str,z)) for z in a]
CH=[(0,(45,57,60,64)),(2.4,(41,57,60,65))]
PH={'bass':N((0,33,110,.45),(.5,33,100,.2),(.75,45,100,.2),(1,36,110,.45),(1.5,33,100,.4),(2,40,110,.2),(2.25,43,100,.2),(2.5,45,110,.45),(3,31,115,.9)),
 'acid':[f'{i*.125}:{p}:{v}:{l}' for i,(p,v,l) in enumerate([(33,120,.11),(33,80,.08),(45,80,.14),(33,127,.11),(36,80,.08),(33,120,.14),(48,90,.11),(43,127,.11)]*4)],
 'lead':N((0,57,105,.45),(.5,60,105,.45),(1,64,110,.6),(1.6,69,115,.5),(2.1,67,105,.4),(2.5,64,105,.45),(3,62,110,1)),
 'pad':[f'{t}:{k}:100:2.3' for t,c in CH for k in c],'drone':N((0,33,100,4.4),(0,40,90,4.4)),
 'keys':[f'{t}:{k}:{v}:{l}' for t,k,v,l in [(0,45,100,.9),(0,57,105,.9),(0,60,105,.9),(0,64,110,.9),(1,69,110,.3),(1.25,72,100,.3),(1.5,76,110,.5),(2,41,100,1),(2,57,105,1),(2,60,105,1),(2,65,110,1),(3.2,64,100,.3),(3.5,67,110,.8)]],
 'stab':N((0,45,110,.2),(.75,45,105,.2),(1.25,48,110,.2),(2,43,110,.2),(2.75,43,105,.2),(3.25,41,110,.3)),'arp':[f'0:{k}:105:4.4' for k in (45,52,57,60)],'arpb':N((0,33,110,4.4),(0,40,105,4.4)),'fx':N((0,45,110,7))}
SO=P+'build/native/model-x-d.so'
def render(i,out,sec=None,extra=()):
    n,ph,_=S[i]; c=['.sdk-tools/host_sim',SO,'render','--program',str(i),'--seconds',str(sec or (8 if ph=='fx' else 6)),'--notes',','.join(PH[ph]),'--24bit','--out',out,*extra]
    r=subprocess.run(c,capture_output=True,text=True); assert r.returncode==0,(n,r.stdout[-300:],r.stderr[-300:]); return read(out)
def read(f):
    w=wave.open(f); b=w.readframes(w.getnframes()); w.close(); import numpy as np
    a=np.frombuffer(b,'u1').reshape(-1,3).astype('i4'); return ((((a[:,0]|a[:,1]<<8|a[:,2]<<16)<<8).astype('i4')>>8)/8388608.).reshape(-1,2)
if __name__=='__main__':
    if sys.argv[1]=='write': write()
    else:
        import math,numpy as np; T=sys.argv[2]; lv=json.load(open(LV)) if os.path.exists(LV) else {}
        def one(i): return float(np.abs(render(i,f'{T}/lv{i}.wav')).max())
        pk=list(ThreadPoolExecutor(6).map(one,range(62))); w=0
        for (n,_,_),p in zip(S,pk): d=20*math.log10(.5/max(p,1e-5)); w=max(w,abs(d)); lv[n]=round(min(6,max(-39,lv.get(n,-10)+d)),1)
        json.dump(lv,open(LV,'w'),indent=1); write(); print('largest correction %.1f dB; loudest %.3f, quietest %.3f'%(w,max(pk),min(pk)),{S[i][0]:round(p,3) for i,p in enumerate(pk) if p<.05})
