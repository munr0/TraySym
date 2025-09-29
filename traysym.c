/* TraySym - Windows Tray Symbol Picker */

#include <windows.h>
#include <shellapi.h>
#include <string.h>
#include <stdlib.h>
#include <dwmapi.h>

// -------- CONSTANTS AND DEFINES --------

#define IDI_TRAYSYM 101         // Icon resource ID
#define SYMBOLS_YAML 102        // YAML resource ID

#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif

// Window Messages and IDs
#define WM_TRAYICON (WM_USER + 1)
#define ID_TRAY_APP_ICON 5000
#define ID_BUTTON_BASE 6000
#define ID_QUIT 7000

// Symbol Configuration
#define MAX_SYMBOLS 256
#define MAX_SYMBOL_LENGTH 64

// Animation Timing
#define CHECKMARK_DURATION 350      // Duration to show checkmark confirmation (ms)
#define FADE_DURATION 100           // Duration to fade out window (ms)
#define FADE_STEPS 10               // Number of fade animation steps
#define FADE_TIMER_ID 3             // Timer ID for fade animation
#define FADE_INTERVAL (FADE_DURATION / FADE_STEPS)

// UI Layout Constants
#define BUTTON_SIZE 32              // Size of each button in pixels
#define BUTTON_PADDING 6            // Spacing between buttons
#define WINDOW_PADDING 24           // Outer padding around content
#define HEADER_HEIGHT 64            // Space reserved for title and subtitle

// Windows 11 Dark Color Scheme
#define WIN11_DARK_BG RGB(32, 32, 32)
#define WIN11_BUTTON_GRAY RGB(72, 72, 72)
#define WIN11_BUTTON_BORDER RGB(255, 255, 255)
#define WIN11_WHITE_TEXT RGB(255, 255, 255)
#define WIN11_HOVER_TEXT RGB(170, 170, 170)

// -------- GLOBAL VARIABLES --------

// Application State
HINSTANCE g_hInstance;
HWND g_hPopupWindow = NULL;

// Symbol Data
wchar_t g_symbols[MAX_SYMBOLS][MAX_SYMBOL_LENGTH];
int g_symbolCount = 0;
int g_symbolRows = 0; 
int g_symbolColumns = 0;

// Button Management
int g_buttonToSymbolMap[256];       // Maps button indices to symbol indices
int g_buttonCount = 0;
int g_hoveredButtonIndex = -1;      // Currently hovered button (-1 = none)

// Animation State
BOOL g_showingCheckmark = FALSE;    // Currently showing checkmark confirmation
int g_fadeStep = 0;                 // Current fade animation step
BOOL g_isClosingWithFade = FALSE;   // Window is in closing fade animation

// Fonts
HFONT g_buttonFont = NULL;          // Font for buttons and general text
HFONT g_titleFont = NULL;           // Font for main title
HFONT g_subtitleFont = NULL;        // Font for subtitle

// -------- FORWARD DECLARATIONS --------

// Core Functions
int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPWSTR lpCmdLine, int nCmdShow);
LRESULT CALLBACK MainWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);
LRESULT CALLBACK PopupWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);

// Window Management
HWND CreatePopupWindow(HWND parent);
void CalculateWindowDimensions(int* width, int* height);
void StartFadeOutAnimation(HWND hwnd);

// UI Control Management
void HideAllChildControls(HWND hwnd);
void ShowAllChildControls(HWND hwnd);

// Resource Management
void LoadSymbolsFromYamlResource();
void InitializeFonts();
void CleanupResources();

// System Integration
void CopyTextToClipboard(HWND hwnd, const wchar_t *text);
void RegisterForStartup();

// -------- UTILITY FUNCTIONS --------

// Calculate optimal window dimensions based on symbol grid
void CalculateWindowDimensions(int* width, int* height) {
    *width = g_symbolColumns * BUTTON_SIZE + (g_symbolColumns - 1) * BUTTON_PADDING + 2 * WINDOW_PADDING;
    *height = g_symbolRows * BUTTON_SIZE + (g_symbolRows - 1) * BUTTON_PADDING + 2 * WINDOW_PADDING + HEADER_HEIGHT;
}

// Copy text to Windows clipboard
void CopyTextToClipboard(HWND hwnd, const wchar_t *text) {
    if (OpenClipboard(hwnd)) {
        EmptyClipboard();
        size_t size = (wcslen(text) + 1) * sizeof(wchar_t);
        HGLOBAL hMem = GlobalAlloc(GMEM_MOVEABLE, size);
        memcpy(GlobalLock(hMem), text, size);
        GlobalUnlock(hMem);
        SetClipboardData(CF_UNICODETEXT, hMem);
        CloseClipboard();
    }
}

// Hide all child controls (used during checkmark display)
void HideAllChildControls(HWND hwnd) {
    HWND hChild = GetWindow(hwnd, GW_CHILD);
    while (hChild) {
        ShowWindow(hChild, SW_HIDE);
        hChild = GetWindow(hChild, GW_HWNDNEXT);
    }
}

// Show all child controls (used when reopening popup)
void ShowAllChildControls(HWND hwnd) {
    HWND hChild = GetWindow(hwnd, GW_CHILD);
    while (hChild) {
        ShowWindow(hChild, SW_SHOW);
        UpdateWindow(hChild);
        hChild = GetWindow(hChild, GW_HWNDNEXT);
    }
}

// Start smooth fade-out animation instead of instant hide
void StartFadeOutAnimation(HWND hwnd) {
    if (!g_isClosingWithFade) { // Prevent multiple simultaneous fade animations
        g_fadeStep = FADE_STEPS;
        g_isClosingWithFade = TRUE;
        SetTimer(hwnd, FADE_TIMER_ID, FADE_INTERVAL, NULL);
    }
}

// -------- RESOURCE MANAGEMENT --------

// Initialize all fonts used in the application
void InitializeFonts() {
    // Main button and text font
    if (!g_buttonFont) {
        g_buttonFont = CreateFontW(
            16, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
            DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
            DEFAULT_QUALITY, DEFAULT_PITCH | FF_MODERN, L"Consolas");
    }

    // Title font (larger and bold)
    if (!g_titleFont) {
        g_titleFont = CreateFontW(
            20, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
            DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
            DEFAULT_QUALITY, DEFAULT_PITCH | FF_MODERN, L"Consolas");
    }

    // Subtitle font (italic)
    if (!g_subtitleFont) {
        g_subtitleFont = CreateFontW(
            14, 0, 0, 0, FW_NORMAL, TRUE, FALSE, FALSE,
            DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
            DEFAULT_QUALITY, DEFAULT_PITCH | FF_MODERN, L"Consolas");
    }
}

// Clean up resources when application exits
void CleanupResources() {
    if (g_buttonFont) {
        DeleteObject(g_buttonFont);
        g_buttonFont = NULL;
    }
    if (g_titleFont) {
        DeleteObject(g_titleFont);
        g_titleFont = NULL;
    }
    if (g_subtitleFont) {
        DeleteObject(g_subtitleFont);
        g_subtitleFont = NULL;
    }
}

// -------- POPUP WINDOW IMPLEMENTATION --------

// Handle popup window messages
LRESULT CALLBACK PopupWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
    case WM_ACTIVATE:
        if (LOWORD(wParam) == WA_INACTIVE) {
            // Delay closing to allow button clicks to process
            SetTimer(hwnd, 1, 50, NULL);
        } else {
            // Cancel close timer if window regains focus
            KillTimer(hwnd, 1);
        }
        break;

    case WM_TIMER:
        switch (wParam) {
        case 1: // Auto-close timer
            KillTimer(hwnd, 1);
            StartFadeOutAnimation(hwnd);
            break;
            
        case 2: // Checkmark display timer
            KillTimer(hwnd, 2);
            g_showingCheckmark = FALSE;
            StartFadeOutAnimation(hwnd);
            break;
            
        case FADE_TIMER_ID: // Fade animation timer
            g_fadeStep--;
            SetLayeredWindowAttributes(hwnd, 0, (255 * g_fadeStep) / FADE_STEPS, LWA_ALPHA);
            
            if (g_fadeStep <= 0) {
                KillTimer(hwnd, FADE_TIMER_ID);
                ShowWindow(hwnd, SW_HIDE);
                SetLayeredWindowAttributes(hwnd, 0, 255, LWA_ALPHA); // Reset opacity
                g_isClosingWithFade = FALSE;
            }
            break;
        }
        break;

    case WM_ACTIVATEAPP:
        if (!wParam) { // App is being deactivated
            StartFadeOutAnimation(hwnd);
        }
        break;

    case WM_KEYDOWN:
        if (wParam == VK_ESCAPE) {
            StartFadeOutAnimation(hwnd);
        }
        break;

    case WM_COMMAND: {
        int controlId = LOWORD(wParam);
        if (controlId >= ID_BUTTON_BASE && controlId < ID_BUTTON_BASE + g_buttonCount) {
            // Handle symbol button click
            int buttonIndex = controlId - ID_BUTTON_BASE;
            int symbolIndex = g_buttonToSymbolMap[buttonIndex];
            CopyTextToClipboard(hwnd, g_symbols[symbolIndex]);
            
            // Show checkmark confirmation
            HideAllChildControls(hwnd);
            g_showingCheckmark = TRUE;
            InvalidateRect(hwnd, NULL, TRUE);
            UpdateWindow(hwnd);
            
            // Set timer to close after confirmation display
            SetTimer(hwnd, 2, CHECKMARK_DURATION, NULL);
        }
        break;
    }

    case WM_DRAWITEM: {
        DRAWITEMSTRUCT* drawInfo = (DRAWITEMSTRUCT*)lParam;
        if (drawInfo->CtlType == ODT_BUTTON && 
            drawInfo->CtlID >= ID_BUTTON_BASE && 
            drawInfo->CtlID < ID_BUTTON_BASE + g_buttonCount) {
            
            // Custom button drawing with Windows 11 styling
            int buttonIndex = drawInfo->CtlID - ID_BUTTON_BASE;
            int symbolIndex = g_buttonToSymbolMap[buttonIndex];
            const wchar_t* buttonText = g_symbols[symbolIndex];
            BOOL isHovered = (g_hoveredButtonIndex == buttonIndex);
            
            // Draw rounded button background
            HRGN hRgn = CreateRoundRectRgn(drawInfo->rcItem.left, drawInfo->rcItem.top, 
                                         drawInfo->rcItem.right, drawInfo->rcItem.bottom, 8, 8);
            
            HBRUSH hBrush = CreateSolidBrush(WIN11_BUTTON_GRAY);
            FillRgn(drawInfo->hDC, hRgn, hBrush);
            DeleteObject(hBrush);
            
            // Draw button border
            HPEN hPen = CreatePen(PS_SOLID, 1, WIN11_BUTTON_BORDER);
            HPEN hOldPen = (HPEN)SelectObject(drawInfo->hDC, hPen);
            HBRUSH hOldBrush = (HBRUSH)SelectObject(drawInfo->hDC, GetStockObject(NULL_BRUSH));
            
            RoundRect(drawInfo->hDC, drawInfo->rcItem.left, drawInfo->rcItem.top,
                     drawInfo->rcItem.right, drawInfo->rcItem.bottom, 8, 8);
            
            SelectObject(drawInfo->hDC, hOldPen);
            SelectObject(drawInfo->hDC, hOldBrush);
            DeleteObject(hPen);
            
            // Draw button text with hover effect
            SetTextColor(drawInfo->hDC, isHovered ? WIN11_HOVER_TEXT : WIN11_WHITE_TEXT);
            SetBkMode(drawInfo->hDC, TRANSPARENT);
            
            HFONT hOldFont = NULL;
            if (g_buttonFont) {
                hOldFont = (HFONT)SelectObject(drawInfo->hDC, g_buttonFont);
            }
            
            DrawTextW(drawInfo->hDC, buttonText, -1, &drawInfo->rcItem, 
                     DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            
            if (hOldFont) {
                SelectObject(drawInfo->hDC, hOldFont);
            }
            
            DeleteObject(hRgn);
            return TRUE;
        }
        break;
    }

    case WM_CTLCOLORBTN:
    case WM_CTLCOLORSTATIC: {
        // Apply Windows 11 theming to child controls
        HDC hdc = (HDC)wParam;
        HWND hControl = (HWND)lParam;
        
        // Apply appropriate font based on control
        wchar_t className[256];
        GetClassNameW(hControl, className, 256);
        BOOL isButton = (wcscmp(className, L"Button") == 0);
        
        SetTextColor(hdc, WIN11_WHITE_TEXT);
        
        if (isButton) {
            SetBkColor(hdc, WIN11_BUTTON_GRAY);
            return (LRESULT)CreateSolidBrush(WIN11_BUTTON_GRAY);
        } else {
            // Background for static text
            SetBkColor(hdc, WIN11_DARK_BG);
            return (LRESULT)CreateSolidBrush(WIN11_DARK_BG);
        }
    }

    case WM_SETCURSOR: {
        // Handle cursor changes and hover tracking
        HWND hCursorWindow = (HWND)wParam;
        if (hCursorWindow != hwnd) {
            int controlId = GetDlgCtrlID(hCursorWindow);
            if (controlId >= ID_BUTTON_BASE && controlId < ID_BUTTON_BASE + g_buttonCount) {
                int newHoveredButton = controlId - ID_BUTTON_BASE;
                
                // Update hover state if changed
                if (g_hoveredButtonIndex != newHoveredButton) {
                    // Redraw previously hovered button
                    if (g_hoveredButtonIndex >= 0) {
                        HWND hOldButton = GetDlgItem(hwnd, ID_BUTTON_BASE + g_hoveredButtonIndex);
                        if (hOldButton) InvalidateRect(hOldButton, NULL, FALSE);
                    }
                    
                    // Update hover state and redraw new button
                    g_hoveredButtonIndex = newHoveredButton;
                    InvalidateRect(hCursorWindow, NULL, FALSE);
                }
                
                SetCursor(LoadCursor(NULL, IDC_HAND));
                return TRUE;
            }
        }
        
        // Clear hover state when not over a button
        if (g_hoveredButtonIndex >= 0) {
            HWND hOldButton = GetDlgItem(hwnd, ID_BUTTON_BASE + g_hoveredButtonIndex);
            if (hOldButton) InvalidateRect(hOldButton, NULL, FALSE);
            g_hoveredButtonIndex = -1;
        }
        
        return DefWindowProc(hwnd, msg, wParam, lParam);
    }

    case WM_PAINT: {
        if (g_showingCheckmark) {
            // Draw large checkmark confirmation
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(hwnd, &ps);
            
            RECT rect;
            GetClientRect(hwnd, &rect);
            
            // Create large font for checkmark
            HFONT hCheckFont = CreateFontW(
                80, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                DEFAULT_QUALITY, DEFAULT_PITCH | FF_MODERN, L"Consolas");
            
            HFONT hOldFont = (HFONT)SelectObject(hdc, hCheckFont);
            SetTextColor(hdc, WIN11_WHITE_TEXT);
            SetBkMode(hdc, TRANSPARENT);
            
            // Draw checkmark (Unicode ✓)
            const wchar_t* checkmark = L"✓";
            DrawTextW(hdc, checkmark, -1, &rect, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            
            SelectObject(hdc, hOldFont);
            DeleteObject(hCheckFont);
            EndPaint(hwnd, &ps);
            return 0;
        }
        break;
    }

    default:
        return DefWindowProc(hwnd, msg, wParam, lParam);
    }
    return 0;
}

// Create and configure the popup window
HWND CreatePopupWindow(HWND parent) {
    // Initialize application state
    g_hoveredButtonIndex = -1;
    g_showingCheckmark = FALSE;
    
    // Calculate window dimensions
    int windowWidth, windowHeight;
    CalculateWindowDimensions(&windowWidth, &windowHeight);

    // Register popup window class
    static BOOL classRegistered = FALSE;
    
    if (!classRegistered) {
        WNDCLASSW wc = {0};
        wc.lpfnWndProc = PopupWndProc;
        wc.hInstance = g_hInstance;
        wc.lpszClassName = L"TraySym_Popup";
        wc.hbrBackground = CreateSolidBrush(WIN11_DARK_BG);
        wc.hCursor = LoadCursor(NULL, IDC_ARROW);
        RegisterClassW(&wc);
        
        classRegistered = TRUE;
    }

    // Create popup window with Windows 11 styling
    HWND hwnd = CreateWindowExW(
        WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE | WS_EX_LAYERED, 
        L"TraySym_Popup", NULL,
        WS_POPUP | WS_BORDER,
        CW_USEDEFAULT, CW_USEDEFAULT, windowWidth, windowHeight,
        parent, NULL, g_hInstance, NULL);

    if (!hwnd) return NULL;

    // Apply Windows 11 modern styling
    DWM_WINDOW_CORNER_PREFERENCE corner = DWMWCP_ROUND;
    DwmSetWindowAttribute(hwnd, DWMWA_WINDOW_CORNER_PREFERENCE, &corner, sizeof(corner));
    
    BOOL darkMode = TRUE;
    DwmSetWindowAttribute(hwnd, DWMWA_USE_IMMERSIVE_DARK_MODE, &darkMode, sizeof(darkMode));
    
    // Set initial opacity for fade animation support
    SetLayeredWindowAttributes(hwnd, 0, 255, LWA_ALPHA);

    // Initialize fonts
    InitializeFonts();

    // Create title and subtitle
    HWND hMainTitle = CreateWindowW(
        L"STATIC", L"TraySym",
        WS_VISIBLE | WS_CHILD | SS_CENTER,
        0, 32, windowWidth, 18,
        hwnd, NULL, g_hInstance, NULL);
    
    if (g_titleFont && hMainTitle) {
        SendMessage(hMainTitle, WM_SETFONT, (WPARAM)g_titleFont, TRUE);
    }

    HWND hSubTitle = CreateWindowW(
        L"STATIC", L"Click to Copy",
        WS_VISIBLE | WS_CHILD | SS_CENTER,
        0, 52, windowWidth, 14,
        hwnd, NULL, g_hInstance, NULL);
    
    if (g_subtitleFont && hSubTitle) {
        SendMessage(hSubTitle, WM_SETFONT, (WPARAM)g_subtitleFont, TRUE);
    }

    // Create symbol button grid
    g_buttonCount = 0;
    int gridStartX = WINDOW_PADDING;
    int gridStartY = HEADER_HEIGHT;
    
    for (int i = 0; i < g_symbolCount; i++) {
        int row = i / g_symbolColumns;
        int col = i % g_symbolColumns;
        
        // Support for wider buttons (consecutive identical symbols)
        int buttonWidth = 1;
        while (i + buttonWidth < g_symbolCount && 
               (i + buttonWidth) / g_symbolColumns == row &&
               wcscmp(g_symbols[i], g_symbols[i + buttonWidth]) == 0) {
            buttonWidth++;
        }
        
        int pixelWidth = buttonWidth * BUTTON_SIZE + (buttonWidth - 1) * BUTTON_PADDING;
        
        HWND hButton = CreateWindowW(
            L"BUTTON", g_symbols[i],
            WS_VISIBLE | WS_CHILD | BS_OWNERDRAW,
            gridStartX + col * (BUTTON_SIZE + BUTTON_PADDING),
            gridStartY + WINDOW_PADDING + row * (BUTTON_SIZE + BUTTON_PADDING),
            pixelWidth, BUTTON_SIZE,
            hwnd, (HMENU)(UINT_PTR)(ID_BUTTON_BASE + g_buttonCount),
            g_hInstance, NULL);
        
        g_buttonToSymbolMap[g_buttonCount] = i;
        g_buttonCount++;
        
        // Force button to show immediately
        ShowWindow(hButton, SW_SHOW);
        UpdateWindow(hButton);
        
        i += buttonWidth - 1; // Skip processed symbols
    }
    
    // Force complete window refresh
    InvalidateRect(hwnd, NULL, TRUE);
    UpdateWindow(hwnd);
    
    return hwnd;
}

// -------- MAIN WINDOW AND APPLICATION --------

// Register application to start with Windows
void RegisterForStartup() {
    HKEY hKey;
    const wchar_t* keyPath = L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Run";
    const wchar_t* valueName = L"TraySym";
    
    // Get full path to current executable
    wchar_t exePath[MAX_PATH];
    GetModuleFileNameW(NULL, exePath, MAX_PATH);
    
    // Open or create the registry key
    if (RegOpenKeyExW(HKEY_CURRENT_USER, keyPath, 0, KEY_SET_VALUE, &hKey) == ERROR_SUCCESS) {
        // Check if we're already registered
        DWORD dataSize = 0;
        if (RegQueryValueExW(hKey, valueName, NULL, NULL, NULL, &dataSize) != ERROR_SUCCESS) {
            // Not registered yet, add it
            RegSetValueExW(hKey, valueName, 0, REG_SZ, 
                          (const BYTE*)exePath, (wcslen(exePath) + 1) * sizeof(wchar_t));
        }
        RegCloseKey(hKey);
    }
}

// Handle main window (hidden tray application) messages
LRESULT CALLBACK MainWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
    case WM_CREATE: {
        // Create system tray icon
        NOTIFYICONDATA nid = {0};
        nid.cbSize = sizeof(nid);
        nid.hWnd = hwnd;
        nid.uID = ID_TRAY_APP_ICON;
        nid.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
        nid.uCallbackMessage = WM_TRAYICON;
        nid.hIcon = LoadIcon(g_hInstance, MAKEINTRESOURCE(IDI_TRAYSYM));
        if (!nid.hIcon) nid.hIcon = LoadIcon(NULL, IDI_APPLICATION);
        wcscpy_s(nid.szTip, sizeof(nid.szTip)/sizeof(nid.szTip[0]), L"TraySym");
        Shell_NotifyIcon(NIM_ADD, &nid);
        break;
    }

    case WM_TRAYICON:
        if (lParam == WM_LBUTTONUP) {
            // Left click - show popup
            if (!g_hPopupWindow) {
                g_hPopupWindow = CreatePopupWindow(hwnd);
            }
            
            // Position popup near cursor
            RECT workArea;
            SystemParametersInfo(SPI_GETWORKAREA, 0, &workArea, 0);

            int windowWidth, windowHeight;
            CalculateWindowDimensions(&windowWidth, &windowHeight);

            POINT cursorPos;
            GetCursorPos(&cursorPos);
            int x = cursorPos.x - windowWidth / 2;
            int y = cursorPos.y - windowHeight - 10;

            // Keep window on screen
            if (x < workArea.left) x = workArea.left + 10;
            if (x + windowWidth > workArea.right) x = workArea.right - windowWidth - 10;
            if (y < workArea.top) y = cursorPos.y + 10;
            if (y + windowHeight > workArea.bottom) y = workArea.bottom - windowHeight - 10;

            SetWindowPos(g_hPopupWindow, HWND_TOPMOST, x, y, windowWidth, windowHeight, SWP_SHOWWINDOW);
            SetWindowPos(g_hPopupWindow, HWND_NOTOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE);
            
            ShowAllChildControls(g_hPopupWindow);
            SetForegroundWindow(g_hPopupWindow);
            SetFocus(g_hPopupWindow);
        }
        else if (lParam == WM_RBUTTONUP) {
            // Right click - show context menu
            HMENU hMenu = CreatePopupMenu();
            AppendMenuW(hMenu, MF_STRING, ID_QUIT, L"Quit");
            POINT pt;
            GetCursorPos(&pt);
            SetForegroundWindow(hwnd);
            TrackPopupMenu(hMenu, TPM_RIGHTBUTTON, pt.x, pt.y, 0, hwnd, NULL);
            DestroyMenu(hMenu);
        }
        break;

    case WM_COMMAND: {
        int commandId = LOWORD(wParam);
        if (commandId == ID_QUIT) {
            DestroyWindow(hwnd);
        }
        break;
    }

    case WM_DESTROY:
        // Clean up tray icon and resources
        Shell_NotifyIcon(NIM_DELETE, &(NOTIFYICONDATA){
            .cbSize = sizeof(NOTIFYICONDATA),
            .hWnd = hwnd,
            .uID = ID_TRAY_APP_ICON});
        
        CleanupResources();
        PostQuitMessage(0);
        break;

    default:
        return DefWindowProc(hwnd, msg, wParam, lParam);
    }
    return 0;
}

// Application entry point
int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPWSTR lpCmdLine, int nCmdShow) {
    g_hInstance = hInstance;
    
    // Register for Windows startup (will only register once)
    RegisterForStartup();
    
    // Load symbol data from embedded resource
    LoadSymbolsFromYamlResource();
    
    // Register main window class (hidden)
    WNDCLASSW wc = {0};
    wc.lpfnWndProc = MainWndProc;
    wc.hInstance = hInstance;
    wc.lpszClassName = L"TraySym_Main";
    RegisterClassW(&wc);

    // Create hidden main window
    HWND hwnd = CreateWindowExW(
        0, wc.lpszClassName, L"TraySym",
        WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT,
        300, 200, NULL, NULL, hInstance, NULL);

    ShowWindow(hwnd, SW_HIDE);

    // Message loop
    MSG msg;
    while (GetMessage(&msg, NULL, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }
    
    return 0;
}

// -------- YAML RESOURCE PARSING --------

// Load Unicode symbols from embedded YAML resource
void LoadSymbolsFromYamlResource() {
    // Find and load the YAML resource
    HRSRC hRes = FindResource(g_hInstance, MAKEINTRESOURCE(SYMBOLS_YAML), RT_RCDATA);
    if (!hRes) return;
    
    HGLOBAL hData = LoadResource(g_hInstance, hRes);
    if (!hData) return;
    
    char* yamlData = (char*)LockResource(hData);
    DWORD yamlSize = SizeofResource(g_hInstance, hRes);
    
    // Create null-terminated copy for parsing
    char* yamlContent = malloc(yamlSize + 1);
    memcpy(yamlContent, yamlData, yamlSize);
    yamlContent[yamlSize] = '\0';
    
    // Initialize counters
    g_symbolCount = 0;
    g_symbolRows = 0;
    g_symbolColumns = 0;
    
    // Parse YAML line by line
    char* line = strtok(yamlContent, "\n\r");
    int inSymbolsSection = 0;
    
    while (line && g_symbolCount < MAX_SYMBOLS) {
        // Remove comments (everything after '#')
        char* comment = strchr(line, '#');
        if (comment) *comment = '\0';
        
        // Check for symbols section start
        if (strstr(line, "symbols:")) {
            inSymbolsSection = 1;
            line = strtok(NULL, "\n\r");
            continue;
        }
        
        if (!inSymbolsSection) {
            line = strtok(NULL, "\n\r");
            continue;
        }
        
        // Parse symbol array lines: - ['sym1', 'sym2', ...]
        if (strstr(line, "- [")) {
            char* arrayStart = strchr(line, '[');
            char* arrayEnd = strrchr(line, ']');
            
            if (arrayStart && arrayEnd && arrayEnd > arrayStart) {
                arrayStart++; // Skip '['
                *arrayEnd = '\0'; // Terminate at ']'
                
                int symbolsInThisRow = 0;
                char* pos = arrayStart;
                
                // Parse quoted symbols
                while (*pos && g_symbolCount < MAX_SYMBOLS) {
                    // Skip whitespace and commas
                    while (*pos && (*pos == ' ' || *pos == '\t' || *pos == ',')) pos++;
                    if (!*pos) break;
                    
                    // Find quoted string (single or double quotes)
                    if (*pos == '"' || *pos == '\'') {
                        char quoteChar = *pos;
                        pos++; // Skip opening quote
                        char* symbolStart = pos;
                        
                        // Find closing quote
                        while (*pos && *pos != quoteChar) pos++;
                        if (*pos == quoteChar) {
                            *pos = '\0'; // Terminate symbol
                            
                            // Convert UTF-8 to wide character
                            MultiByteToWideChar(CP_UTF8, 0, symbolStart, -1, 
                                              g_symbols[g_symbolCount], MAX_SYMBOL_LENGTH);
                            
                            g_symbolCount++;
                            symbolsInThisRow++;
                            pos++; // Skip closing quote
                        } else {
                            pos++;
                        }
                    } else {
                        pos++;
                    }
                }
                
                // Track maximum columns
                if (symbolsInThisRow > g_symbolColumns) {
                    g_symbolColumns = symbolsInThisRow;
                }
                g_symbolRows++;
            }
        }
        line = strtok(NULL, "\n\r");
    }
    
    free(yamlContent);
}
