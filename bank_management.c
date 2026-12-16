/*
 * ============================================================
 *  BANK MANAGEMENT SYSTEM  -  C Mini Project
 * ============================================================
 *  Features : Account creation, deposit, withdrawal, fund
 *             transfer, mini statement, PIN change, account
 *             closure, admin panel, file-based storage.
 *  Storage  : bank_data.txt (accounts), transactions.txt (log)
 *  Compile  : gcc bank_management.c -o bank_management
 * ============================================================
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <time.h>

#define MAX_ACCOUNTS   200
#define DATA_FILE      "bank_data.txt"
#define TXN_FILE       "transactions.txt"
#define SAMPLE_FILE    "sample_data.txt"
#define ADMIN_PASSWORD "admin123"
#define MIN_BALANCE    500.0
#define STATEMENT_ROWS 5

typedef struct {
    int    accNo;
    char   name[50];
    int    pin;
    char   type[10];      /* "Savings" or "Current" */
    double balance;
    char   phone[15];
} Account;

static Account accounts[MAX_ACCOUNTS];
static int     accountCount = 0;

/* ---------------------- Input helpers ---------------------- */

static void readLine(const char *prompt, char *buf, size_t size) {
    printf("%s", prompt);
    if (!fgets(buf, (int)size, stdin)) {      /* EOF: exit cleanly */
        printf("\nInput closed. Exiting.\n");
        exit(0);
    }
    buf[strcspn(buf, "\r\n")] = '\0';
#ifdef ECHO_INPUT   /* used only to generate screenshots from scripted input */
    printf("%s\n", buf);
#endif
}

static int readInt(const char *prompt) {
    char buf[64], *end;
    long v;
    for (;;) {
        readLine(prompt, buf, sizeof buf);
        v = strtol(buf, &end, 10);
        if (end != buf && *end == '\0') return (int)v;
        printf("  Invalid number, try again.\n");
    }
}

static double readAmount(const char *prompt) {
    char buf[64], *end;
    double v;
    for (;;) {
        readLine(prompt, buf, sizeof buf);
        v = strtod(buf, &end);
        if (end != buf && *end == '\0' && v > 0) return v;
        printf("  Invalid amount. Enter a positive number.\n");
    }
}

static void line(void) {
    printf("------------------------------------------------------\n");
}

static void header(const char *title) {
    printf("\n======================================================\n");
    printf("  %s\n", title);
    printf("======================================================\n");
}

/* ---------------------- File handling ---------------------- */

static int findIndex(int accNo) {
    for (int i = 0; i < accountCount; i++)
        if (accounts[i].accNo == accNo) return i;
    return -1;
}

/* Load accounts from a file. Existing account numbers are skipped.
 * Returns number of accounts added. */
static int loadAccounts(const char *filename) {
    FILE *fp = fopen(filename, "r");
    char row[256];
    int added = 0;
    if (!fp) return -1;

    while (fgets(row, sizeof row, fp) && accountCount < MAX_ACCOUNTS) {
        Account a;
        if (sscanf(row, "%d|%49[^|]|%d|%9[^|]|%lf|%14s",
                   &a.accNo, a.name, &a.pin, a.type,
                   &a.balance, a.phone) == 6) {
            if (findIndex(a.accNo) == -1) {
                accounts[accountCount++] = a;
                added++;
            }
        }
    }
    fclose(fp);
    return added;
}

static void saveAccounts(void) {
    FILE *fp = fopen(DATA_FILE, "w");
    if (!fp) { printf("  Error: cannot write %s\n", DATA_FILE); return; }
    for (int i = 0; i < accountCount; i++)
        fprintf(fp, "%d|%s|%d|%s|%.2f|%s\n",
                accounts[i].accNo, accounts[i].name, accounts[i].pin,
                accounts[i].type, accounts[i].balance, accounts[i].phone);
    fclose(fp);
}

static void logTransaction(int accNo, const char *type, double amount, double balAfter) {
    FILE *fp = fopen(TXN_FILE, "a");
    char stamp[32];
    time_t now = time(NULL);
    if (!fp) return;
    strftime(stamp, sizeof stamp, "%Y-%m-%d %H:%M:%S", localtime(&now));
    fprintf(fp, "%d|%s|%.2f|%.2f|%s\n", accNo, type, amount, balAfter, stamp);
    fclose(fp);
}

static int nextAccountNumber(void) {
    int max = 1000;
    for (int i = 0; i < accountCount; i++)
        if (accounts[i].accNo > max) max = accounts[i].accNo;
    return max + 1;
}

/* ---------------------- Account operations ---------------------- */

static int validPhone(const char *p) {
    if (strlen(p) != 10) return 0;
    for (int i = 0; p[i]; i++) if (!isdigit((unsigned char)p[i])) return 0;
    return 1;
}

static void createAccount(void) {
    Account a;
    int choice, pin;

    header("CREATE NEW ACCOUNT");
    if (accountCount >= MAX_ACCOUNTS) { printf("  Bank is full.\n"); return; }

    do {
        readLine("  Full name           : ", a.name, sizeof a.name);
    } while (a.name[0] == '\0');
    for (char *c = a.name; *c; c++) if (*c == '|') *c = ' ';

    for (;;) {
        readLine("  Phone (10 digits)   : ", a.phone, sizeof a.phone);
        if (validPhone(a.phone)) break;
        printf("  Phone must be exactly 10 digits.\n");
    }

    do {
        choice = readInt("  Type (1=Savings, 2=Current): ");
    } while (choice != 1 && choice != 2);
    strcpy(a.type, choice == 1 ? "Savings" : "Current");

    for (;;) {
        a.balance = readAmount("  Opening deposit     : ");
        if (a.balance >= MIN_BALANCE) break;
        printf("  Minimum opening deposit is Rs. %.2f\n", MIN_BALANCE);
    }

    for (;;) {
        pin = readInt("  Set 4-digit PIN     : ");
        if (pin >= 1000 && pin <= 9999) break;
        printf("  PIN must be 4 digits (1000-9999).\n");
    }
    a.pin = pin;
    a.accNo = nextAccountNumber();

    accounts[accountCount++] = a;
    saveAccounts();
    logTransaction(a.accNo, "OPENING", a.balance, a.balance);

    line();
    printf("  Account created successfully!\n");
    printf("  Your Account Number : %d\n", a.accNo);
    printf("  Please remember your PIN.\n");
}

static int login(void) {
    int accNo = readInt("  Account number : ");
    int idx = findIndex(accNo);
    if (idx == -1) { printf("  Account not found.\n"); return -1; }

    for (int attempt = 1; attempt <= 3; attempt++) {
        int pin = readInt("  PIN            : ");
        if (pin == accounts[idx].pin) return idx;
        printf("  Wrong PIN (%d/3).\n", attempt);
    }
    printf("  Too many failed attempts. Returning to menu.\n");
    return -1;
}

static void showDetails(const Account *a) {
    line();
    printf("  Account No : %d\n", a->accNo);
    printf("  Holder     : %s\n", a->name);
    printf("  Type       : %s\n", a->type);
    printf("  Phone      : %s\n", a->phone);
    printf("  Balance    : Rs. %.2f\n", a->balance);
    line();
}

static void deposit(int idx) {
    double amt = readAmount("  Amount to deposit : Rs. ");
    accounts[idx].balance += amt;
    saveAccounts();
    logTransaction(accounts[idx].accNo, "DEPOSIT", amt, accounts[idx].balance);
    printf("  Deposited Rs. %.2f. New balance: Rs. %.2f\n", amt, accounts[idx].balance);
}

static void withdraw(int idx) {
    double amt = readAmount("  Amount to withdraw: Rs. ");
    if (amt > accounts[idx].balance) {
        printf("  Insufficient funds. Available: Rs. %.2f\n", accounts[idx].balance);
        return;
    }
    if (accounts[idx].balance - amt < MIN_BALANCE) {
        printf("  Denied: minimum balance of Rs. %.2f must be maintained.\n", MIN_BALANCE);
        return;
    }
    accounts[idx].balance -= amt;
    saveAccounts();
    logTransaction(accounts[idx].accNo, "WITHDRAW", amt, accounts[idx].balance);
    printf("  Withdrawn Rs. %.2f. New balance: Rs. %.2f\n", amt, accounts[idx].balance);
}

static void transfer(int idx) {
    int toAcc = readInt("  Recipient account no: ");
    int toIdx = findIndex(toAcc);
    double amt;

    if (toIdx == -1)  { printf("  Recipient account not found.\n"); return; }
    if (toIdx == idx) { printf("  Cannot transfer to your own account.\n"); return; }

    printf("  Recipient: %s\n", accounts[toIdx].name);
    amt = readAmount("  Amount to transfer: Rs. ");

    if (accounts[idx].balance - amt < MIN_BALANCE) {
        printf("  Denied: balance would fall below Rs. %.2f.\n", MIN_BALANCE);
        return;
    }
    accounts[idx].balance   -= amt;
    accounts[toIdx].balance += amt;
    saveAccounts();
    logTransaction(accounts[idx].accNo,   "TRANSFER_OUT", amt, accounts[idx].balance);
    logTransaction(accounts[toIdx].accNo, "TRANSFER_IN",  amt, accounts[toIdx].balance);
    printf("  Transferred Rs. %.2f to %s. New balance: Rs. %.2f\n",
           amt, accounts[toIdx].name, accounts[idx].balance);
}

static void miniStatement(int accNo) {
    FILE *fp = fopen(TXN_FILE, "r");
    char rows[STATEMENT_ROWS][128];
    char buf[128];
    int count = 0;

    if (!fp) { printf("  No transactions yet.\n"); return; }

    while (fgets(buf, sizeof buf, fp)) {
        int no;
        if (sscanf(buf, "%d|", &no) == 1 && no == accNo) {
            if (count < STATEMENT_ROWS) {
                strcpy(rows[count++], buf);
            } else {                       /* keep only the latest rows */
                for (int i = 1; i < STATEMENT_ROWS; i++) strcpy(rows[i-1], rows[i]);
                strcpy(rows[STATEMENT_ROWS-1], buf);
            }
        }
    }
    fclose(fp);

    line();
    printf("  MINI STATEMENT (last %d transactions)\n", STATEMENT_ROWS);
    line();
    printf("  %-19s %-13s %10s %12s\n", "Date/Time", "Type", "Amount", "Balance");
    for (int i = 0; i < count; i++) {
        int no; char type[20], stamp[32]; double amt, bal;
        if (sscanf(rows[i], "%d|%19[^|]|%lf|%lf|%31[^\n]", &no, type, &amt, &bal, stamp) == 5)
            printf("  %-19s %-13s %10.2f %12.2f\n", stamp, type, amt, bal);
    }
    if (count == 0) printf("  (no transactions)\n");
    line();
}

static void changePin(int idx) {
    int oldPin = readInt("  Current PIN : ");
    int newPin;
    if (oldPin != accounts[idx].pin) { printf("  Incorrect PIN.\n"); return; }
    for (;;) {
        newPin = readInt("  New 4-digit PIN: ");
        if (newPin >= 1000 && newPin <= 9999) break;
        printf("  PIN must be 4 digits.\n");
    }
    accounts[idx].pin = newPin;
    saveAccounts();
    printf("  PIN changed successfully.\n");
}

static void removeAccountAt(int idx) {
    for (int i = idx; i < accountCount - 1; i++) accounts[i] = accounts[i + 1];
    accountCount--;
    saveAccounts();
}

/* Returns 1 if account was closed */
static int closeAccount(int idx) {
    char ans[8];
    printf("  Closing account will pay out Rs. %.2f.\n", accounts[idx].balance);
    readLine("  Type YES to confirm: ", ans, sizeof ans);
    if (strcmp(ans, "YES") != 0) { printf("  Cancelled.\n"); return 0; }
    logTransaction(accounts[idx].accNo, "CLOSED", accounts[idx].balance, 0.0);
    printf("  Account %d closed. Please collect Rs. %.2f.\n",
           accounts[idx].accNo, accounts[idx].balance);
    removeAccountAt(idx);
    return 1;
}

/* ---------------------- Menus ---------------------- */

static void customerMenu(int idx) {
    int choice;
    printf("\n  Welcome, %s!\n", accounts[idx].name);
    do {
        header("CUSTOMER MENU");
        printf("  1. Deposit\n  2. Withdraw\n  3. Transfer funds\n");
        printf("  4. Account details\n  5. Mini statement\n");
        printf("  6. Change PIN\n  7. Close account\n  0. Logout\n");
        choice = readInt("  Choice: ");
        switch (choice) {
            case 1: deposit(idx); break;
            case 2: withdraw(idx); break;
            case 3: transfer(idx); break;
            case 4: showDetails(&accounts[idx]); break;
            case 5: miniStatement(accounts[idx].accNo); break;
            case 6: changePin(idx); break;
            case 7: if (closeAccount(idx)) return; break;
            case 0: printf("  Logged out.\n"); break;
            default: printf("  Invalid choice.\n");
        }
    } while (choice != 0);
}

static void listAll(void) {
    line();
    printf("  %-6s %-20s %-8s %-11s %12s\n", "AccNo", "Name", "Type", "Phone", "Balance");
    line();
    for (int i = 0; i < accountCount; i++)
        printf("  %-6d %-20s %-8s %-11s %12.2f\n", accounts[i].accNo, accounts[i].name,
               accounts[i].type, accounts[i].phone, accounts[i].balance);
    line();
    printf("  Total accounts: %d\n", accountCount);
}

static void searchByName(void) {
    char key[50], lowName[50], lowKey[50];
    int found = 0;
    readLine("  Name to search: ", key, sizeof key);
    for (int i = 0; key[i]; i++) lowKey[i] = (char)tolower((unsigned char)key[i]), lowKey[i+1] = '\0';
    if (key[0] == '\0') lowKey[0] = '\0';
    for (int i = 0; i < accountCount; i++) {
        int j;
        for (j = 0; accounts[i].name[j]; j++) lowName[j] = (char)tolower((unsigned char)accounts[i].name[j]);
        lowName[j] = '\0';
        if (strstr(lowName, lowKey)) {
            if (!found) line();
            printf("  %d  %-20s %-8s Rs. %.2f\n", accounts[i].accNo, accounts[i].name,
                   accounts[i].type, accounts[i].balance);
            found++;
        }
    }
    if (!found) printf("  No matching accounts.\n"); else line();
}

static void bankSummary(void) {
    double total = 0, sav = 0, cur = 0;
    int ns = 0, nc = 0;
    for (int i = 0; i < accountCount; i++) {
        total += accounts[i].balance;
        if (strcmp(accounts[i].type, "Savings") == 0) { sav += accounts[i].balance; ns++; }
        else { cur += accounts[i].balance; nc++; }
    }
    line();
    printf("  Total accounts   : %d (Savings: %d, Current: %d)\n", accountCount, ns, nc);
    printf("  Savings holdings : Rs. %.2f\n", sav);
    printf("  Current holdings : Rs. %.2f\n", cur);
    printf("  Total deposits   : Rs. %.2f\n", total);
    line();
}

static void adminMenu(void) {
    char pw[40];
    int choice;
    readLine("  Admin password: ", pw, sizeof pw);
    if (strcmp(pw, ADMIN_PASSWORD) != 0) { printf("  Access denied.\n"); return; }

    do {
        header("ADMIN PANEL");
        printf("  1. List all accounts\n  2. Search by name\n");
        printf("  3. Bank summary\n  4. Delete an account\n  0. Logout\n");
        choice = readInt("  Choice: ");
        switch (choice) {
            case 1: listAll(); break;
            case 2: searchByName(); break;
            case 3: bankSummary(); break;
            case 4: {
                int no = readInt("  Account number to delete: ");
                int idx = findIndex(no);
                if (idx == -1) printf("  Account not found.\n");
                else { removeAccountAt(idx); printf("  Account %d deleted.\n", no); }
                break;
            }
            case 0: printf("  Admin logged out.\n"); break;
            default: printf("  Invalid choice.\n");
        }
    } while (choice != 0);
}

static void importSample(void) {
    int n = loadAccounts(SAMPLE_FILE);
    if (n < 0) { printf("  Could not open %s.\n", SAMPLE_FILE); return; }
    saveAccounts();
    printf("  Imported %d new account(s) from %s.\n", n, SAMPLE_FILE);
}

int main(void) {
    int choice;
    loadAccounts(DATA_FILE);          /* silently starts empty if file missing */

    do {
        header("BANK MANAGEMENT SYSTEM");
        printf("  1. Create new account\n  2. Customer login\n");
        printf("  3. Admin login\n  4. Import sample data\n  0. Exit\n");
        choice = readInt("  Choice: ");
        switch (choice) {
            case 1: createAccount(); break;
            case 2: { int idx = login(); if (idx >= 0) customerMenu(idx); break; }
            case 3: adminMenu(); break;
            case 4: importSample(); break;
            case 0: printf("\n  Thank you for banking with us. Goodbye!\n"); break;
            default: printf("  Invalid choice.\n");
        }
    } while (choice != 0);
    return 0;
}
