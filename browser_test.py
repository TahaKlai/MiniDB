from playwright.sync_api import sync_playwright
import os
with sync_playwright() as driver:
    browser=driver.chromium.launch(channel=os.environ.get('CHANNEL','chrome'))
    for name,w,h in [('desktop',1440,1100),('mobile',390,844)]:
        page=browser.new_page(viewport=dict(width=w,height=h))
        page.goto('http://127.0.0.1:50920')
        page.wait_for_selector('td',timeout=5000)
        page.click('#demo')
        page.wait_for_selector('text=Identical rows')
        assert page.locator('td').count()==32
        assert page.evaluate('document.documentElement.scrollWidth<=innerWidth')
        page.screenshot(path=name+'.png',full_page=True)
        page.click('#next')
        assert 'level 1' in page.inner_text('#detail')
        page.fill('#sql','select missing from orders')
        page.press('#sql','Control+Enter')
        page.wait_for_selector('text=Unknown column')
        page.fill('#sql','select * from orders where id=-2')
        page.click('#run')
        page.wait_for_selector('text=No matching rows')
        page.close()
    browser.close()
