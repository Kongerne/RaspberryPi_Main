>[!warning]
>DELETE TEXT AFTER CREATING REPO. 


>[!attention]
>This is the general README file in case there is any software or code in this project. 

Use cases for this file could include, but are not limited to:
- Instructions for flashing or setting up a coding environment
- Short description of what the code is supposed to do *(the code itself should be written in a way that is some what easy to understand)*
- Block diagrams explaining more complex parts
- **Limit the use of spaces for file names**

## Building

From the repository root, configure and build both applications with:

```sh
cmake -S Software -B build
cmake --build build --parallel
```

This creates one executable:

- `build/PRJK3` runs the HTTP backend and Raspberry Pi UART controller together.