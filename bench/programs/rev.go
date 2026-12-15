package main

import "fmt"

func main() {
	var n int64 = 20000
	var buf [1000]int64
	var i int64 = 0
	var acc int64 = 0
	for i < 1000 {
		buf[i] = i
		i++
	}
	var r int64 = 0
	for r < n {
		i = 999
		for i >= 0 {
			acc += buf[i]
			i--
		}
		r++
	}
	fmt.Println(acc)
}
