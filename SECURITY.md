# Security

MoleCam handles your webcam, installs with administrator rights, and runs a DLL inside Windows' camera service. Problems there matter.

**Please report them privately:** on GitHub, open **Security > Report a vulnerability** in this repository. Do not open a public issue.

Say what you did, what happened, and which build you used. `%LOCALAPPDATA%\MoleCam\log.txt` often helps, and never holds pictures.

These matter most:
- The room, or a live picture, showing when it should be black, blurred or frozen
- Another program posing as the app, or getting its files installed
- MoleCam using the network, except for `MoleCamUpdate.exe` looking for updates here
- An update being installed that molehome did not sign
- Anything that lets a program without administrator rights gain them

Only the newest build from `main` gets fixes. This is a spare-time project, so there is no promised response time.
