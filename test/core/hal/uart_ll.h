/* Stand-in for ESP-IDF's hal/uart_ll.h, for the host tests: just the bit
* that says whether bytes with a parity or stop bit error are thrown away */

#ifndef GAZ_TECH_INDUSTRIES_SBUS_TEST_CORE_UART_LL_H_
#define GAZ_TECH_INDUSTRIES_SBUS_TEST_CORE_UART_LL_H_

struct uart_dev_t {
  bool err_wr_mask;
};
inline uart_dev_t *FakeUart(int num) {
  static uart_dev_t uarts[3] = {};
  return &uarts[num];
}
#define UART_LL_GET_HW(num) FakeUart(num)
inline void uart_ll_discard_error_data(uart_dev_t *hw, bool discard) {
  hw->err_wr_mask = discard;
}

#endif  // GAZ_TECH_INDUSTRIES_SBUS_TEST_CORE_UART_LL_H_
