#include "news.h"

QString News::version()
{
    return QStringLiteral(RAYE_NEWS_VERSION);
}

QList<NewsPoint> News::points()
{
    return {
        {ki18nd("raye_shell_whatsnew", "Settings keeps its list of categories"),
         ki18nd("raye_shell_whatsnew", "In the Windows 11 style, the list stays on the left, on the first page too."),
         QStringLiteral("raye-settings"),
         {}},
        {ki18nd("raye_shell_whatsnew", "A new menu on the desktop"),
         ki18nd("raye_shell_whatsnew", "Right-click the desktop for View, Sort by, New and Personalize."),
         QString(),
         {}},
        {ki18nd("raye_shell_whatsnew", "A closer Windows 10 style"),
         ki18nd("raye_shell_whatsnew", "Square menus, flat tiles in three sizes and a lower taskbar. You choose the style in Settings."),
         QStringLiteral("raye-settings"),
         {QStringLiteral("personalization/themes")}},
    };
}
