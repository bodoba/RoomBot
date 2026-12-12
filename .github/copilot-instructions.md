
# General Guidelines

- Always answer question in english.
- Be concise and to the point.
- Avoid unnecessary verbosity.
- Ask clarifying questions if the request is ambiguous.

# Project Objectives

The goal is to use the Roomba as a robotic platform and implement the control yourself. The Roomba has an Orange PI PC Plus mounted on it, which is connected to the Mac host via Wi-Fi. A Python application should be developed on the Mac to control the Roomba and visualize sensor data.

# Project Coding Rules

Language:
- ISO C99

Formatting:
- K&R style
- 4 spaces indentation
- UNIX line endings

Control Flow:
- Avoid early return
- Avoid continue
- Avoid complex nesting

Comments:
- Doxygen style comments
- Public APIs always documented

Header:
- Always include a GPLv3 license header tpo new files

Error Handling:
- Always check return values
- Explicit error paths
- No silent failures

Linux:
- Prefer POSIX compliant APIs
- Avoid GNU-specific extensions unless justified

Reviews:
- Be critical
- Prioritize correctness over style
- Highlight risks first